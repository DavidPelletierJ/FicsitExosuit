#include "FPAPowerArmor.h"
#include "FPAHudWidget.h"
#include "FicsitPowerArmorModule.h"
#include "FGCharacterPlayer.h"
#include "FGDynamicStruct.h"
#include "Net/UnrealNetwork.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"

AFPAPowerArmor::AFPAPowerArmor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	mEquipmentSlot = EEquipmentSlot::ES_BODY;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	// Energy only needs a few updates a second.
	PrimaryActorTick.TickInterval = 0.1f;
}

void AFPAPowerArmor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPAPowerArmor, Energy);
	DOREPLIFETIME(AFPAPowerArmor, MaxEnergy);
}

void AFPAPowerArmor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && IsEquipped())
	{
		MaxEnergy = BaseMaxEnergy;
		Energy = FMath::Clamp(Energy + BaseRechargeRate * DeltaSeconds, 0.f, MaxEnergy);

		TimeSinceFlush += DeltaSeconds;
		if (TimeSinceFlush >= 10.f)
		{
			TimeSinceFlush = 0.f;
			FlushItemState();
		}
	}

	// The HUD belongs to whoever is wearing the suit on this machine.
	const bool bWantHud = IsEquipped() && IsLocalInstigator();
	if (bWantHud && !HudWidget)
	{
		ShowHud();
	}
	else if (!bWantHud && HudWidget)
	{
		HideHud();
	}
	if (HudWidget)
	{
		HudWidget->SetEnergy(Energy, MaxEnergy);
	}
}

void AFPAPowerArmor::Equip(AFGCharacterPlayer* Character)
{
	Super::Equip(Character);
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Power armor equipped (energy %.1f / %.1f MJ)"), Energy, MaxEnergy);
}

void AFPAPowerArmor::UnEquip()
{
	if (HasAuthority())
	{
		FlushItemState();
	}
	HideHud();
	Super::UnEquip();
}

void AFPAPowerArmor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HideHud();
	Super::EndPlay(EndPlayReason);
}

void AFPAPowerArmor::LoadFromItemState_Implementation(const FFGDynamicStruct& ItemState)
{
	Super::LoadFromItemState_Implementation(ItemState);

	MaxEnergy = BaseMaxEnergy;
	if (const FFPAPowerArmorItemState* State = ItemState.GetValuePtr<FFPAPowerArmorItemState>())
	{
		// A brand-new suit (Energy < 0) starts empty and charges up.
		Energy = State->Energy >= 0.f ? FMath::Min(State->Energy, MaxEnergy) : 0.f;
	}
	else
	{
		Energy = 0.f;
	}
}

FFGDynamicStruct AFPAPowerArmor::SaveToItemState_Implementation() const
{
	FFPAPowerArmorItemState State;
	State.Energy = Energy;
	return FFGDynamicStruct(State);
}

void AFPAPowerArmor::ShowHud()
{
	APawn* PawnInstigator = GetInstigator();
	APlayerController* PC = PawnInstigator ? Cast<APlayerController>(PawnInstigator->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}
	HudWidget = CreateWidget<UFPAHudWidget>(PC, UFPAHudWidget::StaticClass());
	if (HudWidget)
	{
		HudWidget->AddToViewport(10);
	}
}

void AFPAPowerArmor::HideHud()
{
	if (HudWidget)
	{
		HudWidget->RemoveFromParent();
		HudWidget = nullptr;
	}
}
