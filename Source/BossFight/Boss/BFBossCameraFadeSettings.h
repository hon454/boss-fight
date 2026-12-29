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

// How the head and the neck, and the torso, leave the screen as one piece each while the player's camera is on them. The boss's material
// draws it.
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

	// The torso as a tube through these points, from the tail to the root of the neck.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade")
	TArray<FBFBossCameraFadeBone> TorsoBones;

	// The scalar parameter of the material, in custom primitive data: 1 leaves only the outline of the torso.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade")
	FName TorsoHiddenParameter;

	// Likewise: 1 leaves nothing of the torso and of the front of the tail.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade")
	FName InsideTorsoParameter;

	// A camera this close to the torso's tube starts to hide the torso.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float TorsoHideDistance = 0.f;

	// The torso comes back when the camera is this far from its tube.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float TorsoShowDistance = 0.f;

	// The torso also goes for a camera this close to the tube of the head and the neck. They leave a hole in the chest. Closer than
	// HideDistance, or a jaw that only brushes the camera takes the torso with it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float TorsoHideDistanceToHead = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float TorsoShowDistanceToHead = 0.f;

	// A camera this close to the torso's tube is in the flesh.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float InsideTorsoHideDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "cm"))
	float InsideTorsoShowDistance = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "s"))
	float TorsoHideSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera Fade", meta = (ClampMin = 0.0, Units = "s"))
	float TorsoShowSeconds = 0.f;
};
