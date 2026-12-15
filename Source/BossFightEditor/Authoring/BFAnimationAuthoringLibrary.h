#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/SubclassOf.h"
#include "BFAnimationAuthoringLibrary.generated.h"

class UAnimationAsset;
class UAnimationModifier;
class UAnimGraphNode_Base;
class UAnimMontage;
class UAnimSequence;
class UEdGraph;
class UEdGraphNode;
class USkeleton;
class USkeletalMesh;
class UMirrorDataTable;

UENUM(BlueprintType)
enum class EBFAnimNodeFunction : uint8
{
	InitialUpdate,
	BecomeRelevant,
	Update
};

UCLASS(NotBlueprintable, HideDropdown)
class UBFAnimationAuthoringLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool ReplaceSkeleton(UAnimationAsset* Asset, USkeleton* NewSkeleton);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraph* GetStateMachineGraph(UEdGraphNode* StateMachineNode);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraphNode* AddState(UEdGraph* StateMachineGraph, const FString& StateName, FVector2D Position);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool ConnectEntry(UEdGraph* StateMachineGraph, UEdGraphNode* State);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraphNode* AddTransition(UEdGraphNode* FromState, UEdGraphNode* ToState, float CrossfadeDuration);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool BindTransitionRuleToBool(UEdGraphNode* Transition, FName BoolName);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool SetTransitionAutomaticRule(UEdGraphNode* Transition, bool bAutomatic);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraphNode* AddAnimGraphNode(UEdGraph* AnimGraph, TSubclassOf<UAnimGraphNode_Base> NodeClass, FVector2D Position);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraphNode* AddSaveCachedPose(UEdGraph* AnimGraph, const FString& CacheName, FVector2D Position);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraphNode* AddUseCachedPose(UEdGraph* Graph, UEdGraphNode* SaveCachedPoseNode, FVector2D Position);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UEdGraph* GetBoundGraph(UEdGraphNode* StateOrTransition);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool SetStateAlwaysResetOnEntry(UEdGraphNode* State, bool bAlwaysResetOnEntry);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool BindNodeFunction(UEdGraphNode* AnimGraphNode, EBFAnimNodeFunction Function, FName FunctionName);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool SetNodePropertyAlwaysDynamic(UEdGraphNode* AnimGraphNode, FName PropertyName, bool bAlwaysDynamic);

	/** Shows or hides the input pins of a custom-property anim node (Control Rig, Linked Anim Graph) for the named variables. Returns how many pins changed. */
	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static int32 SetCustomPropertyPinsVisible(UEdGraphNode* AnimGraphNode, const TArray<FName>& PropertyNames, bool bVisible);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static TArray<FString> DescribeStateMachine(UEdGraph* StateMachineGraph);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool ApplyAnimationModifier(UAnimationModifier* Modifier, UAnimSequence* Sequence);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool AddSlotToGroup(USkeleton* Skeleton, FName SlotName, FName GroupName);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static FName GetSlotGroupName(const USkeleton* Skeleton, FName SlotName);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UMirrorDataTable* CreateMirrorDataTable(USkeleton* Skeleton, const FString& PackagePath, const FString& AssetName);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool AddPreviewAttachedAsset(USkeletalMesh* Mesh, UObject* Asset, FName AttachPointName);

	// Replaces the montage's sections: one per name, starting at StartTimes (montage seconds, ascending, the first at 0),
	// each linked to the name at the same index of NextNames (None ends the montage there). Python does not reach
	// UAnimMontage::CompositeSections.
	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool SetMontageSections(UAnimMontage* Montage, const TArray<FName>& Names, const TArray<float>& StartTimes, const TArray<FName>& NextNames);

	// Adds a socket to the skeleton on the bone when the skeleton has no socket of that name. True when it added one. A socket
	// that is already there keeps its bone, location and rotation: someone may have placed it by hand. Python does not reach
	// USkeleton::Sockets.
	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool AddSkeletonSocketIfMissing(USkeleton* Skeleton, FName SocketName, FName BoneName, FVector RelativeLocation, FRotator RelativeRotation);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool SetSkeletalMeshEditorPreviewAnimation(USkeletalMesh* Mesh, UAnimationAsset* Animation, float Position);
};
