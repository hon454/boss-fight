#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "BFCameraAuthoringLibrary.generated.h"

UCLASS(NotBlueprintable, HideDropdown)
class UBFCameraAuthoringLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

#if WITH_EDITOR
public:
	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static UObject* NewInstancedObject(UObject* Outer, const FString& ClassPath, FName RegisterInArrayProperty);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool SetObjectReference(UObject* Target, FName PropertyName, UObject* Value);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool AddObjectToArray(UObject* Target, FName PropertyName, UObject* Value);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool AddStructArrayDataParameter(UObject* CameraObject, const FString& ParameterName, UObject* TargetNode, FName TargetPropertyName, const FString& StructPath);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool BuildCameraObject(UObject* CameraObject);

	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool HasParameterDefinition(UObject* CameraObject, FName ParameterName);
#endif
};
