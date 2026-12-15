#include "Authoring/BFAnimationAuthoringLibrary.h"

#include "AnimGraphNode_Base.h"
#include "AnimGraphNode_CustomProperty.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "AnimGraphNode_StateMachineBase.h"
#include "AnimGraphNode_TransitionResult.h"
#include "AnimStateEntryNode.h"
#include "AnimStateNode.h"
#include "AnimStateTransitionNode.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/MirrorDataTable.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/Skeleton.h"
#include "AnimationModifier.h"
#include "AnimationStateMachineGraph.h"
#include "AnimationStateMachineSchema.h"
#include "BossFightEditor.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "Engine/Blueprint.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "AnimPreviewInstance.h"
#include "Animation/DebugSkelMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "IPersonaPreviewScene.h"
#include "IPersonaToolkit.h"
#include "ISkeletalMeshEditor.h"
#include "Subsystems/AssetEditorSubsystem.h"

namespace
{
	void MarkStructurallyModified(const UEdGraphNode* Node)
	{
		if (UBlueprint* Blueprint = Node ? FBlueprintEditorUtils::FindBlueprintForNode(Node) : nullptr)
		{
			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		}
	}

	UAnimGraphNode_TransitionResult* FindTransitionResult(const UEdGraph* RuleGraph)
	{
		if (!RuleGraph)
		{
			return nullptr;
		}
		for (UEdGraphNode* Node : RuleGraph->Nodes)
		{
			if (UAnimGraphNode_TransitionResult* Result = Cast<UAnimGraphNode_TransitionResult>(Node))
			{
				return Result;
			}
		}
		return nullptr;
	}

	FString DescribeRule(const UAnimStateTransitionNode* Transition)
	{
		const UAnimGraphNode_TransitionResult* Result = FindTransitionResult(Transition->BoundGraph);
		const UEdGraphPin* CanEnter = Result ? Result->FindPin(TEXT("bCanEnterTransition")) : nullptr;
		if (!CanEnter || CanEnter->LinkedTo.Num() == 0)
		{
			return TEXT("unbound");
		}
		const UK2Node_VariableGet* Getter = Cast<UK2Node_VariableGet>(CanEnter->LinkedTo[0]->GetOwningNode());
		return Getter ? Getter->VariableReference.GetMemberName().ToString() : TEXT("other");
	}

	FMemberReference* FindNodeFunction(UAnimGraphNode_Base* Node, EBFAnimNodeFunction Function, FName& OutPropertyName)
	{
		switch (Function)
		{
		case EBFAnimNodeFunction::InitialUpdate:
			OutPropertyName = GET_MEMBER_NAME_CHECKED(UAnimGraphNode_Base, InitialUpdateFunction);
			return &Node->InitialUpdateFunction;
		case EBFAnimNodeFunction::BecomeRelevant:
			OutPropertyName = GET_MEMBER_NAME_CHECKED(UAnimGraphNode_Base, BecomeRelevantFunction);
			return &Node->BecomeRelevantFunction;
		case EBFAnimNodeFunction::Update:
			OutPropertyName = GET_MEMBER_NAME_CHECKED(UAnimGraphNode_Base, UpdateFunction);
			return &Node->UpdateFunction;
		}
		return nullptr;
	}
}

bool UBFAnimationAuthoringLibrary::ReplaceSkeleton(UAnimationAsset* Asset, USkeleton* NewSkeleton)
{
	if (!Asset || !NewSkeleton)
	{
		return false;
	}

	Asset->Modify();
	const bool bReplaced = Asset->ReplaceSkeleton(NewSkeleton);
	if (bReplaced)
	{
		Asset->MarkPackageDirty();
	}
	UE_LOG(LogBossFightEditor, Log, TEXT("ReplaceSkeleton %s -> %s: %s"), *Asset->GetPathName(), *NewSkeleton->GetPathName(), bReplaced ? TEXT("replaced") : TEXT("failed"));
	return bReplaced;
}

UEdGraph* UBFAnimationAuthoringLibrary::GetStateMachineGraph(UEdGraphNode* StateMachineNode)
{
	const UAnimGraphNode_StateMachineBase* Machine = Cast<UAnimGraphNode_StateMachineBase>(StateMachineNode);
	return Machine ? Machine->EditorStateMachineGraph : nullptr;
}

UEdGraphNode* UBFAnimationAuthoringLibrary::AddState(UEdGraph* StateMachineGraph, const FString& StateName, FVector2D Position)
{
	if (!Cast<UAnimationStateMachineGraph>(StateMachineGraph) || StateName.IsEmpty())
	{
		return nullptr;
	}

	UAnimStateNode* State = FEdGraphSchemaAction_NewStateNode::SpawnNodeFromTemplate<UAnimStateNode>(
		StateMachineGraph, NewObject<UAnimStateNode>(), FVector2f(Position), false);
	if (!State || !State->BoundGraph)
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("AddState %s failed"), *StateName);
		return nullptr;
	}
	FBlueprintEditorUtils::RenameGraph(State->BoundGraph, StateName);
	MarkStructurallyModified(State);
	return State;
}

bool UBFAnimationAuthoringLibrary::ConnectEntry(UEdGraph* StateMachineGraph, UEdGraphNode* State)
{
	const UAnimationStateMachineGraph* Machine = Cast<UAnimationStateMachineGraph>(StateMachineGraph);
	UAnimStateNode* Target = Cast<UAnimStateNode>(State);
	if (!Machine || !Machine->EntryNode || !Target)
	{
		return false;
	}

	UEdGraphPin* EntryPin = Machine->EntryNode->GetOutputPin();
	EntryPin->BreakAllPinLinks();
	const bool bConnected = Machine->GetSchema()->TryCreateConnection(EntryPin, Target->GetInputPin());
	MarkStructurallyModified(Target);
	return bConnected;
}

UEdGraphNode* UBFAnimationAuthoringLibrary::AddTransition(UEdGraphNode* FromState, UEdGraphNode* ToState, float CrossfadeDuration)
{
	UAnimStateNodeBase* From = Cast<UAnimStateNodeBase>(FromState);
	UAnimStateNodeBase* To = Cast<UAnimStateNodeBase>(ToState);
	if (!From || !To || From->GetGraph() != To->GetGraph())
	{
		return nullptr;
	}

	const FVector2f Position((From->NodePosX + To->NodePosX) * 0.5f, (From->NodePosY + To->NodePosY) * 0.5f);
	UAnimStateTransitionNode* Transition = FEdGraphSchemaAction_NewStateNode::SpawnNodeFromTemplate<UAnimStateTransitionNode>(
		From->GetGraph(), NewObject<UAnimStateTransitionNode>(), Position, false);
	if (!Transition)
	{
		return nullptr;
	}
	Transition->CreateConnections(From, To);
	Transition->CrossfadeDuration = CrossfadeDuration;
	MarkStructurallyModified(Transition);
	return Transition;
}

bool UBFAnimationAuthoringLibrary::BindTransitionRuleToBool(UEdGraphNode* Transition, FName BoolName)
{
	const UAnimStateTransitionNode* TransitionNode = Cast<UAnimStateTransitionNode>(Transition);
	UEdGraph* RuleGraph = TransitionNode ? TransitionNode->BoundGraph.Get() : nullptr;
	UAnimGraphNode_TransitionResult* Result = FindTransitionResult(RuleGraph);
	UEdGraphPin* CanEnter = Result ? Result->FindPin(TEXT("bCanEnterTransition")) : nullptr;
	if (!CanEnter || BoolName.IsNone())
	{
		return false;
	}

	FGraphNodeCreator<UK2Node_VariableGet> Creator(*RuleGraph);
	UK2Node_VariableGet* Getter = Creator.CreateNode(false);
	Getter->VariableReference.SetSelfMember(BoolName);
	Getter->NodePosX = Result->NodePosX - 250;
	Getter->NodePosY = Result->NodePosY;
	Creator.Finalize();

	UEdGraphPin* Value = Getter->GetValuePin();
	if (!Value || Value->PinType.PinCategory != UEdGraphSchema_K2::PC_Boolean)
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BindTransitionRuleToBool: %s is not a bool on the anim instance"), *BoolName.ToString());
		RuleGraph->RemoveNode(Getter);
		return false;
	}

	CanEnter->BreakAllPinLinks();
	const bool bConnected = RuleGraph->GetSchema()->TryCreateConnection(Value, CanEnter);
	MarkStructurallyModified(Result);
	return bConnected;
}

bool UBFAnimationAuthoringLibrary::SetTransitionAutomaticRule(UEdGraphNode* Transition, bool bAutomatic)
{
	UAnimStateTransitionNode* TransitionNode = Cast<UAnimStateTransitionNode>(Transition);
	if (!TransitionNode)
	{
		return false;
	}
	TransitionNode->Modify();
	TransitionNode->bAutomaticRuleBasedOnSequencePlayerInState = bAutomatic;
	MarkStructurallyModified(TransitionNode);
	return true;
}

UEdGraphNode* UBFAnimationAuthoringLibrary::AddAnimGraphNode(UEdGraph* AnimGraph, TSubclassOf<UAnimGraphNode_Base> NodeClass, FVector2D Position)
{
	if (!AnimGraph || !NodeClass || NodeClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}
	FGraphNodeCreator<UAnimGraphNode_Base> Creator(*AnimGraph);
	UAnimGraphNode_Base* Node = Creator.CreateNode(false, NodeClass);
	Node->NodePosX = FMath::RoundToInt(Position.X);
	Node->NodePosY = FMath::RoundToInt(Position.Y);
	Creator.Finalize();
	MarkStructurallyModified(Node);
	return Node;
}

UEdGraphNode* UBFAnimationAuthoringLibrary::AddSaveCachedPose(UEdGraph* AnimGraph, const FString& CacheName, FVector2D Position)
{
	if (!AnimGraph || CacheName.IsEmpty())
	{
		return nullptr;
	}
	FGraphNodeCreator<UAnimGraphNode_SaveCachedPose> Creator(*AnimGraph);
	UAnimGraphNode_SaveCachedPose* Node = Creator.CreateNode(false);
	Node->CacheName = CacheName;
	Node->NodePosX = FMath::RoundToInt(Position.X);
	Node->NodePosY = FMath::RoundToInt(Position.Y);
	Creator.Finalize();
	MarkStructurallyModified(Node);
	return Node;
}

UEdGraphNode* UBFAnimationAuthoringLibrary::AddUseCachedPose(UEdGraph* Graph, UEdGraphNode* SaveCachedPoseNode, FVector2D Position)
{
	UAnimGraphNode_SaveCachedPose* Save = Cast<UAnimGraphNode_SaveCachedPose>(SaveCachedPoseNode);
	if (!Graph || !Save)
	{
		return nullptr;
	}
	FGraphNodeCreator<UAnimGraphNode_UseCachedPose> Creator(*Graph);
	UAnimGraphNode_UseCachedPose* Node = Creator.CreateNode(false);
	Node->SaveCachedPoseNode = Save;
	Node->NodePosX = FMath::RoundToInt(Position.X);
	Node->NodePosY = FMath::RoundToInt(Position.Y);
	Creator.Finalize();
	MarkStructurallyModified(Node);
	return Node;
}

UEdGraph* UBFAnimationAuthoringLibrary::GetBoundGraph(UEdGraphNode* StateOrTransition)
{
	const UAnimStateNodeBase* Node = Cast<UAnimStateNodeBase>(StateOrTransition);
	return Node ? Node->GetBoundGraph() : nullptr;
}

bool UBFAnimationAuthoringLibrary::SetStateAlwaysResetOnEntry(UEdGraphNode* State, bool bAlwaysResetOnEntry)
{
	UAnimStateNode* StateNode = Cast<UAnimStateNode>(State);
	if (!StateNode)
	{
		return false;
	}
	StateNode->Modify();
	StateNode->bAlwaysResetOnEntry = bAlwaysResetOnEntry;
	MarkStructurallyModified(StateNode);
	return true;
}

bool UBFAnimationAuthoringLibrary::BindNodeFunction(UEdGraphNode* AnimGraphNode, EBFAnimNodeFunction Function, FName FunctionName)
{
	UAnimGraphNode_Base* Node = Cast<UAnimGraphNode_Base>(AnimGraphNode);
	const UBlueprint* Blueprint = Node ? FBlueprintEditorUtils::FindBlueprintForNode(Node) : nullptr;
	const UClass* InstanceClass = Blueprint ? Blueprint->ParentClass.Get() : nullptr;
	if (!InstanceClass || !InstanceClass->FindFunctionByName(FunctionName))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BindNodeFunction: %s is not a function of the anim instance parent class"), *FunctionName.ToString());
		return false;
	}

	FName PropertyName;
	FMemberReference* Reference = FindNodeFunction(Node, Function, PropertyName);
	if (!Reference)
	{
		return false;
	}

	Node->Modify();
	Reference->SetSelfMember(FunctionName);
	FPropertyChangedEvent Event(FindFProperty<FProperty>(UAnimGraphNode_Base::StaticClass(), PropertyName));
	Node->PostEditChangeProperty(Event);
	MarkStructurallyModified(Node);
	return true;
}

bool UBFAnimationAuthoringLibrary::SetNodePropertyAlwaysDynamic(UEdGraphNode* AnimGraphNode, FName PropertyName, bool bAlwaysDynamic)
{
	UAnimGraphNode_Base* Node = Cast<UAnimGraphNode_Base>(AnimGraphNode);
	const UScriptStruct* NodeType = Node ? Node->GetFNodeType() : nullptr;
	if (!NodeType || !NodeType->FindPropertyByName(PropertyName))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("SetNodePropertyAlwaysDynamic: %s is not a property of the node"), *PropertyName.ToString());
		return false;
	}

	Node->Modify();
	if (bAlwaysDynamic)
	{
		Node->AlwaysDynamicProperties.Add(PropertyName);
	}
	else
	{
		Node->AlwaysDynamicProperties.Remove(PropertyName);
	}
	MarkStructurallyModified(Node);
	return true;
}

int32 UBFAnimationAuthoringLibrary::SetCustomPropertyPinsVisible(UEdGraphNode* AnimGraphNode, const TArray<FName>& PropertyNames, bool bVisible)
{
	UAnimGraphNode_CustomProperty* Node = Cast<UAnimGraphNode_CustomProperty>(AnimGraphNode);
	// CustomPinProperties is protected and has no editor access, so it is reached by reflection.
	const FArrayProperty* ArrayProperty = FindFProperty<FArrayProperty>(UAnimGraphNode_CustomProperty::StaticClass(), TEXT("CustomPinProperties"));
	if (!Node || !ArrayProperty)
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("SetCustomPropertyPinsVisible: not a custom-property anim node"));
		return 0;
	}

	TArray<FOptionalPinFromProperty>& Pins = *ArrayProperty->ContainerPtrToValuePtr<TArray<FOptionalPinFromProperty>>(Node);
	if (Pins.Num() == 0)
	{
		// The list is filled from the target class when the node is reconstructed.
		Node->ReconstructNode();
	}

	Node->Modify();
	int32 Changed = 0;
	for (FOptionalPinFromProperty& Pin : Pins)
	{
		if (PropertyNames.Contains(Pin.PropertyName) && Pin.bShowPin != bVisible)
		{
			Pin.bShowPin = bVisible;
			++Changed;
		}
	}
	for (const FName& Name : PropertyNames)
	{
		if (!Pins.ContainsByPredicate([&Name](const FOptionalPinFromProperty& Pin) { return Pin.PropertyName == Name; }))
		{
			UE_LOG(LogBossFightEditor, Warning, TEXT("SetCustomPropertyPinsVisible: %s is not an exposable variable of the node"), *Name.ToString());
		}
	}

	if (Changed > 0)
	{
		Node->ReconstructNode();
		MarkStructurallyModified(Node);
	}
	return Changed;
}

TArray<FString> UBFAnimationAuthoringLibrary::DescribeStateMachine(UEdGraph* StateMachineGraph)
{
	TArray<FString> Lines;
	const UAnimationStateMachineGraph* Machine = Cast<UAnimationStateMachineGraph>(StateMachineGraph);
	if (!Machine)
	{
		return Lines;
	}

	if (Machine->EntryNode && Machine->EntryNode->GetOutputPin()->LinkedTo.Num() > 0)
	{
		const UAnimStateNodeBase* First = Cast<UAnimStateNodeBase>(Machine->EntryNode->GetOutputPin()->LinkedTo[0]->GetOwningNode());
		Lines.Add(FString::Printf(TEXT("entry -> %s"), First ? *First->GetStateName() : TEXT("?")));
	}
	for (const UEdGraphNode* Node : Machine->Nodes)
	{
		if (const UAnimStateNode* State = Cast<UAnimStateNode>(Node))
		{
			Lines.Add(FString::Printf(TEXT("state %s reset_on_entry=%d"), *State->GetStateName(), State->bAlwaysResetOnEntry ? 1 : 0));
		}
	}
	for (const UEdGraphNode* Node : Machine->Nodes)
	{
		if (const UAnimStateTransitionNode* Transition = Cast<UAnimStateTransitionNode>(Node))
		{
			const UAnimStateNodeBase* From = Transition->GetPreviousState();
			const UAnimStateNodeBase* To = Transition->GetNextState();
			Lines.Add(FString::Printf(TEXT("transition %s -> %s crossfade %.3f rule %s automatic=%d%s"), From ? *From->GetStateName() : TEXT("?"),
				To ? *To->GetStateName() : TEXT("?"), Transition->CrossfadeDuration, *DescribeRule(Transition), Transition->bAutomaticRuleBasedOnSequencePlayerInState ? 1 : 0,
				Transition->LogicType == ETransitionLogicType::TLT_Inertialization ? TEXT(" inertialization") : TEXT("")));
		}
	}
	return Lines;
}

bool UBFAnimationAuthoringLibrary::ApplyAnimationModifier(UAnimationModifier* Modifier, UAnimSequence* Sequence)
{
	if (!Modifier || !Sequence)
	{
		return false;
	}
	Sequence->Modify();
	Modifier->ApplyToAnimationSequence(Sequence);
	Sequence->MarkPackageDirty();
	return true;
}

bool UBFAnimationAuthoringLibrary::AddSlotToGroup(USkeleton* Skeleton, FName SlotName, FName GroupName)
{
	if (!Skeleton || SlotName.IsNone() || GroupName.IsNone())
	{
		return false;
	}
	Skeleton->Modify();
	Skeleton->AddSlotGroupName(GroupName);
	Skeleton->SetSlotGroupName(SlotName, GroupName);
	Skeleton->MarkPackageDirty();
	return Skeleton->ContainsSlotName(SlotName) && Skeleton->GetSlotGroupName(SlotName) == GroupName;
}

bool UBFAnimationAuthoringLibrary::AddSkeletonSocketIfMissing(USkeleton* Skeleton, FName SocketName, FName BoneName, FVector RelativeLocation, FRotator RelativeRotation)
{
	if (!Skeleton || SocketName.IsNone() || Skeleton->GetReferenceSkeleton().FindBoneIndex(BoneName) == INDEX_NONE || Skeleton->FindSocket(SocketName))
	{
		return false;
	}
	Skeleton->Modify();
	USkeletalMeshSocket* Socket = NewObject<USkeletalMeshSocket>(Skeleton, NAME_None, RF_Transactional);
	Socket->SocketName = SocketName;
	Socket->BoneName = BoneName;
	Socket->RelativeLocation = RelativeLocation;
	Socket->RelativeRotation = RelativeRotation;
	Skeleton->Sockets.Add(Socket);
	Skeleton->MarkPackageDirty();
	return true;
}

FName UBFAnimationAuthoringLibrary::GetSlotGroupName(const USkeleton* Skeleton, FName SlotName)
{
	return Skeleton && Skeleton->ContainsSlotName(SlotName) ? Skeleton->GetSlotGroupName(SlotName) : NAME_None;
}

UMirrorDataTable* UBFAnimationAuthoringLibrary::CreateMirrorDataTable(USkeleton* Skeleton, const FString& PackagePath, const FString& AssetName)
{
	if (!Skeleton || PackagePath.IsEmpty() || AssetName.IsEmpty())
	{
		return nullptr;
	}
	const FString PackageName = PackagePath / AssetName;
	if (FindPackage(nullptr, *PackageName) || FPackageName::DoesPackageExist(PackageName))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("CreateMirrorDataTable %s already exists"), *PackageName);
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackageName);
	UMirrorDataTable* Table = NewObject<UMirrorDataTable>(Package, *AssetName, RF_Public | RF_Standalone | RF_Transactional);
	Table->RowStruct = FMirrorTableRow::StaticStruct();
	Table->Skeleton = Skeleton;
	FAssetRegistryModule::AssetCreated(Table);
	Table->MarkPackageDirty();
	return Table;
}

bool UBFAnimationAuthoringLibrary::AddPreviewAttachedAsset(USkeletalMesh* Mesh, UObject* Asset, FName AttachPointName)
{
	if (!Mesh || !Asset || AttachPointName.IsNone())
	{
		return false;
	}
	FPreviewAssetAttachContainer& Container = Mesh->GetPreviewAttachedAssetContainer();
	if (Container.GetAttachedObjectByAttachName(AttachPointName) == Asset)
	{
		return true;
	}
	Mesh->Modify();
	Container.AddUniqueAttachedObject(Asset, AttachPointName);
	UE_LOG(LogBossFightEditor, Log, TEXT("AddPreviewAttachedAsset %s on %s.%s"), *Asset->GetPathName(), *Mesh->GetPathName(), *AttachPointName.ToString());
	return true;
}

bool UBFAnimationAuthoringLibrary::SetMontageSections(UAnimMontage* Montage, const TArray<FName>& Names, const TArray<float>& StartTimes, const TArray<FName>& NextNames)
{
	if (!Montage || Names.IsEmpty() || Names.Num() != StartTimes.Num() || Names.Num() != NextNames.Num() || !FMath::IsNearlyZero(StartTimes[0]))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("SetMontageSections: needs a montage and equal-length names, start times (first 0) and next names"));
		return false;
	}
	// Segments set from Python do not refresh the stored length until the montage is reloaded.
	const float Length = Montage->CalculateSequenceLength();
	if (!FMath::IsNearlyEqual(Length, Montage->GetPlayLength(), UE_KINDA_SMALL_NUMBER))
	{
		Montage->Modify();
		Montage->SetCompositeLength(Length);
	}
	for (int32 Index = 1; Index < StartTimes.Num(); ++Index)
	{
		if (StartTimes[Index] <= StartTimes[Index - 1] || StartTimes[Index] >= Montage->GetPlayLength())
		{
			UE_LOG(LogBossFightEditor, Warning, TEXT("SetMontageSections: start times must rise and stay inside %s (%.3fs)"), *Montage->GetPathName(), Montage->GetPlayLength());
			return false;
		}
	}
	Montage->Modify();
	Montage->CompositeSections.Reset();
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		FCompositeSection& Section = Montage->CompositeSections.AddDefaulted_GetRef();
		Section.SectionName = Names[Index];
		Section.NextSectionName = NextNames[Index];
		Section.Link(Montage, StartTimes[Index]);
	}
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	UE_LOG(LogBossFightEditor, Log, TEXT("SetMontageSections %s: %d sections"), *Montage->GetPathName(), Montage->CompositeSections.Num());
	return true;
}

bool UBFAnimationAuthoringLibrary::SetSkeletalMeshEditorPreviewAnimation(USkeletalMesh* Mesh, UAnimationAsset* Animation, float Position)
{
	UAssetEditorSubsystem* AssetEditors = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
	IAssetEditorInstance* Editor = AssetEditors && Mesh ? AssetEditors->FindEditorForAsset(Mesh, false) : nullptr;
	if (!Editor || !Animation || Editor->GetEditorName() != FName(TEXT("SkeletalMeshEditor")))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("SetSkeletalMeshEditorPreviewAnimation: no open skeletal mesh editor"));
		return false;
	}
	ISkeletalMeshEditor* MeshEditor = static_cast<ISkeletalMeshEditor*>(static_cast<FAssetEditorToolkit*>(Editor));
	TSharedRef<IPersonaPreviewScene> PreviewScene = MeshEditor->GetPersonaToolkit()->GetPreviewScene();
	PreviewScene->SetPreviewAnimationAsset(Animation);
	UDebugSkelMeshComponent* Component = PreviewScene->GetPreviewMeshComponent();
	if (!Component || !Component->PreviewInstance || PreviewScene->GetPreviewAnimationAsset() != Animation)
	{
		return false;
	}
	Component->PreviewInstance->SetPosition(Position);
	Component->PreviewInstance->SetPlaying(false);
	return true;
}
