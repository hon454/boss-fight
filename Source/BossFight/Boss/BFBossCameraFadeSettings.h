#pragma once

#include "Engine/DataAsset.h"
#include "BFBossCameraFadeSettings.generated.h"

USTRUCT(BlueprintType)
struct FBFBossCameraFadeBone
{
	GENERATED_BODY()

	// A bone or a socket.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade")
	FName Bone;

	// From the bone to the skin around it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float Radius = 0.f;
};

// How the head and the neck leave the screen as one piece while the player's camera is on them. The boss's material draws it.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossCameraFadeSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The neck and the head as a tube through these points, from the root of the neck to the snout and back to the tongue.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade")
	TArray<FBFBossCameraFadeBone> Bones;

	// The scalar parameter of the material, in custom primitive data: 0 draws the head and the neck, 1 hides them.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade")
	FName HiddenParameter;

	// A camera this close to the tube starts to hide them.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float HideDistance = 0.f;

	// They come back when the camera is this far from the tube. Farther than HideDistance, or a head that sways at that distance flickers.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float ShowDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "s"))
	float HideSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "s"))
	float ShowSeconds = 0.f;
};
