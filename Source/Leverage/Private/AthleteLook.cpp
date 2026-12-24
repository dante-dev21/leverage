// How the athlete looks. Nothing here takes part in physics.
#include "Athlete.h"
#include "Look/AthleteSkin.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

void AAthlete::CreateLook()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Kit(TEXT("/Game/Look/M_Kit.M_Kit"));
	KitMaterial = Kit.Object;
	Skin = CreateDefaultSubobject<UAthleteSkin>(TEXT("Skin"));
	Skin->SetupAttachment(RootComponent);
	Skin->Follow(Parts);
}

void AAthlete::PaintLook()
{
	if (!Paint)
	{
		Skin->Wear(KitMaterial);
		Paint = Skin->CreateDynamicMaterialInstance(0, KitMaterial);
	}
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Jersey"), JerseyColor);
		Paint->SetVectorParameterValue(TEXT("Trim"), TrimColor);
		Paint->SetVectorParameterValue(TEXT("Pants"), PantsColor);
		Paint->SetVectorParameterValue(TEXT("Helmet"), HelmetColor);
		Paint->SetVectorParameterValue(TEXT("Skin"), SkinColor);
		Paint->SetScalarParameterValue(TEXT("Number"), FMath::Clamp(JerseyNumber, 0, 99));
	}
}
