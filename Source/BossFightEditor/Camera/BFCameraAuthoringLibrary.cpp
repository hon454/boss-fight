#include "Camera/BFCameraAuthoringLibrary.h"

#include "BossFightEditor.h"
#include "Core/BaseCameraObject.h"
#include "Core/CameraAsset.h"
#include "Core/CameraObjectInterface.h"
#include "Core/CameraObjectInterfaceParameterDefinition.h"
#include "Core/CameraRigAsset.h"
#include "Core/ObjectTreeGraphObject.h"

UObject* UBFCameraAuthoringLibrary::NewInstancedObject(UObject* Outer, const FString& ClassPath, FName RegisterInArrayProperty)
{
	UClass* Class = Outer ? FindObject<UClass>(nullptr, *ClassPath) : nullptr;
	if (!Class)
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BFCameraAuthoring NewInstancedObject class not found: %s"), *ClassPath);
		return nullptr;
	}

	Outer->Modify();
	UObject* Instance = NewObject<UObject>(Outer, Class, NAME_None, RF_Transactional);
	if (!RegisterInArrayProperty.IsNone() && !AddObjectToArray(Outer, RegisterInArrayProperty, Instance))
	{
		return nullptr;
	}
	return Instance;
}

bool UBFCameraAuthoringLibrary::SetObjectReference(UObject* Target, FName PropertyName, UObject* Value)
{
	FObjectPropertyBase* Property = Target ? FindFProperty<FObjectPropertyBase>(Target->GetClass(), PropertyName) : nullptr;
	if (!Property || (Value && !Value->IsA(Property->PropertyClass)))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BFCameraAuthoring SetObjectReference failed: %s.%s"), *GetNameSafe(Target), *PropertyName.ToString());
		return false;
	}

	Target->Modify();
	Property->SetObjectPropertyValue_InContainer(Target, Value);
	Target->MarkPackageDirty();
	return true;
}

bool UBFCameraAuthoringLibrary::AddObjectToArray(UObject* Target, FName PropertyName, UObject* Value)
{
	FArrayProperty* ArrayProperty = Target ? FindFProperty<FArrayProperty>(Target->GetClass(), PropertyName) : nullptr;
	FObjectPropertyBase* InnerProperty = ArrayProperty ? CastField<FObjectPropertyBase>(ArrayProperty->Inner) : nullptr;
	if (!InnerProperty || !Value || !Value->IsA(InnerProperty->PropertyClass))
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BFCameraAuthoring AddObjectToArray failed: %s.%s"), *GetNameSafe(Target), *PropertyName.ToString());
		return false;
	}

	Target->Modify();
	FScriptArrayHelper ArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(Target));
	const int32 NewIndex = ArrayHelper.AddValue();
	InnerProperty->SetObjectPropertyValue(ArrayHelper.GetRawPtr(NewIndex), Value);
	Target->MarkPackageDirty();
	return true;
}

UObject* UBFCameraAuthoringLibrary::AddStructArrayDataParameter(UObject* CameraObject, const FString& ParameterName, UObject* TargetNode, FName TargetPropertyName, const FString& StructPath)
{
	UBaseCameraObject* BaseCameraObject = Cast<UBaseCameraObject>(CameraObject);
	const UScriptStruct* Struct = FindObject<UScriptStruct>(nullptr, *StructPath);
	if (!BaseCameraObject || !TargetNode || !Struct)
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BFCameraAuthoring AddStructArrayDataParameter failed: %s"), *ParameterName);
		return nullptr;
	}

	BaseCameraObject->Modify();
	UCameraObjectInterfaceDataParameter* DataParameter = NewObject<UCameraObjectInterfaceDataParameter>(BaseCameraObject, NAME_None, RF_Transactional);
	DataParameter->DataType = ECameraContextDataType::Struct;
	DataParameter->DataContainerType = ECameraContextDataContainerType::Array;
	DataParameter->DataTypeObject = Struct;
	DataParameter->InterfaceParameterName = ParameterName;
	BaseCameraObject->Interface.DataParameters.Add(DataParameter);

	UCameraObjectInterfaceParameterGetter* Getter = NewObject<UCameraObjectInterfaceParameterGetter>(BaseCameraObject, NAME_None, RF_Transactional);
	Getter->ParameterGuid = DataParameter->GetGuid();
	BaseCameraObject->Connections.Add(Getter, NAME_None, TargetNode, TargetPropertyName);
	BaseCameraObject->MarkPackageDirty();
	return Getter->ParameterGuid.IsValid() ? Getter : nullptr;
}

bool UBFCameraAuthoringLibrary::SetGraphNodePosition(UObject* GraphObject, FName GraphName, int32 X, int32 Y)
{
	IObjectTreeGraphObject* TreeGraphObject = Cast<IObjectTreeGraphObject>(GraphObject);
	if (!TreeGraphObject)
	{
		UE_LOG(LogBossFightEditor, Warning, TEXT("BFCameraAuthoring SetGraphNodePosition failed: %s"), *GetNameSafe(GraphObject));
		return false;
	}

	TreeGraphObject->OnGraphNodeMoved(GraphName, X, Y, true);
	return true;
}

bool UBFCameraAuthoringLibrary::BuildCameraObject(UObject* CameraObject)
{
	if (UCameraRigAsset* Rig = Cast<UCameraRigAsset>(CameraObject))
	{
		Rig->BuildCameraRig();
		return true;
	}
	if (UCameraAsset* Camera = Cast<UCameraAsset>(CameraObject))
	{
		Camera->BuildCamera();
		return true;
	}
	return false;
}

bool UBFCameraAuthoringLibrary::HasParameterDefinition(UObject* CameraObject, FName ParameterName)
{
	const UBaseCameraObject* BaseCameraObject = Cast<UBaseCameraObject>(CameraObject);
	FCameraObjectInterfaceParameterDefinition Definition;
	return BaseCameraObject && BaseCameraObject->FindParameterDefinitionByName(ParameterName, Definition) && Definition.DataID.IsValid();
}

