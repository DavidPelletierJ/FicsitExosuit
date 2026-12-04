#include "FPAPowerArmor.h"
#include "FPAContent.h"
#include "FPAHudWidget.h"
#include "FPAModuleScreen.h"
#include "FicsitPowerArmorModule.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGDynamicStruct.h"
#include "Net/UnrealNetwork.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"

AFPAPowerArmor::AFPAPowerArmor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	mEquipmentSlot = EEquipmentSlot::ES_BODY;
	ModuleScreenKey = EKeys::K;

	// Every frame: the module key is polled, and a short tap must not be missed.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void AFPAPowerArmor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPAPowerArmor, Energy);
	DOREPLIFETIME(AFPAPowerArmor, Modules);
}

FFPASuitStats AFPAPowerArmor::GetStats() const
{
	FFPASuitStats Stats;
	Stats.MaxEnergy = BaseMaxEnergy;
	Stats.RechargeRate = BaseRechargeRate;
	for (const TSubclassOf<UFPAModuleDescriptor>& Module : Modules)
	{
		if (const UFPAModuleDescriptor* Defaults = Module ? Module->GetDefaultObject<UFPAModuleDescriptor>() : nullptr)
		{
			Stats.MaxEnergy += Defaults->CapacityBonus;
			Stats.RechargeRate += Defaults->RechargeBonus;
			Stats.Drain += Defaults->PassiveDrain;
		}
	}
	Stats.MaxEnergy = FMath::Max(Stats.MaxEnergy, 0.f);
	return Stats;
}

void AFPAPowerArmor::NormalizeSlots()
{
	Modules.SetNum(FMath::Max(NumModuleSlots, 0));
}

void AFPAPowerArmor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && IsEquipped())
	{
		const FFPASuitStats Stats = GetStats();
		Energy = FMath::Clamp(Energy + (Stats.RechargeRate - Stats.Drain) * DeltaSeconds, 0.f, Stats.MaxEnergy);

		TimeSinceFlush += DeltaSeconds;
		if (TimeSinceFlush >= 10.f)
		{
			TimeSinceFlush = 0.f;
			FlushItemState();
		}
	}

	UpdateLocalUi();
}

// ---------------------------------------------------------------------------------------------------------------------
// Local UI: HUD bar and module screen, only for whoever wears the suit on this machine

APlayerController* AFPAPowerArmor::GetLocalWearerController() const
{
	if (!IsEquipped() || !IsLocalInstigator())
	{
		return nullptr;
	}
	const APawn* PawnInstigator = GetInstigator();
	return PawnInstigator ? Cast<APlayerController>(PawnInstigator->GetController()) : nullptr;
}

void AFPAPowerArmor::UpdateLocalUi()
{
	APlayerController* PC = GetLocalWearerController();
	if (!PC)
	{
		HideAllUi();
		return;
	}

	if (!HudWidget)
	{
		HudWidget = CreateWidget<UFPAHudWidget>(PC, UFPAHudWidget::StaticClass());
		if (HudWidget)
		{
			HudWidget->AddToViewport(10);
		}
	}
	if (HudWidget)
	{
		HudWidget->SetEnergy(Energy, GetStats().MaxEnergy);
	}

	// Edge-detect the key ourselves. While the module screen is open it has keyboard focus and handles the key itself;
	// while any other menu shows the mouse cursor, the key is ignored so it doesn't fire under the game's own UI.
	const bool bKeyDown = PC->IsInputKeyDown(ModuleScreenKey);
	if (bKeyDown && !bModuleKeyWasDown && !ModuleScreen && !PC->bShowMouseCursor)
	{
		ToggleModuleScreen();
	}
	bModuleKeyWasDown = bKeyDown;
}

void AFPAPowerArmor::ToggleModuleScreen()
{
	if (ModuleScreen)
	{
		ModuleScreen->Close();
		ModuleScreen = nullptr;
		// If it was closed with the module key, that key is still held: wait for its release before reopening.
		bModuleKeyWasDown = true;
		return;
	}
	APlayerController* PC = GetLocalWearerController();
	if (!PC)
	{
		return;
	}
	ModuleScreen = CreateWidget<UFPAModuleScreen>(PC, UFPAModuleScreen::StaticClass());
	if (ModuleScreen)
	{
		ModuleScreen->Open(this, ModuleScreenKey);
	}
}

void AFPAPowerArmor::HideAllUi()
{
	if (ModuleScreen)
	{
		ModuleScreen->Close();
		ModuleScreen = nullptr;
	}
	if (HudWidget)
	{
		HudWidget->RemoveFromParent();
		HudWidget = nullptr;
	}
	bModuleKeyWasDown = false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Modules

void AFPAPowerArmor::RequestInstallModule(TSubclassOf<UFPAModuleDescriptor> Module)
{
	Server_InstallModule(Module);
}

void AFPAPowerArmor::RequestRemoveModule(int32 SlotIndex)
{
	Server_RemoveModule(SlotIndex);
}

void AFPAPowerArmor::Server_InstallModule_Implementation(TSubclassOf<UFPAModuleDescriptor> Module)
{
	AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	UFGInventoryComponent* Inventory = Wearer ? Wearer->GetInventory() : nullptr;
	if (!Module || !Inventory || !Inventory->HasItems(Module, 1))
	{
		return;
	}
	NormalizeSlots();
	const int32 FreeSlot = Modules.IndexOfByKey(nullptr);
	if (FreeSlot == INDEX_NONE)
	{
		return;
	}
	Inventory->Remove(Module, 1);
	Modules[FreeSlot] = Module;
	FlushItemState();
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Installed %s in slot %d"), *Module->GetName(), FreeSlot);
}

int32 AFPAPowerArmor::InstallFromInventoryStack(UFGInventoryComponent* Source, int32 SourceIndex)
{
	FInventoryStack Stack;
	if (!HasAuthority() || !Source || !Source->GetStackFromIndex(SourceIndex, Stack) || !Stack.HasItems())
	{
		return 0;
	}
	const TSubclassOf<UFGItemDescriptor> ItemClass = Stack.Item.GetItemClass();
	if (!ItemClass || !ItemClass->IsChildOf(UFPAModuleDescriptor::StaticClass()))
	{
		return 0;
	}
	NormalizeSlots();
	int32 Installed = 0;
	for (int32 Slot = 0; Slot < Modules.Num() && Installed < Stack.NumItems; ++Slot)
	{
		if (!Modules[Slot])
		{
			Modules[Slot] = TSubclassOf<UFPAModuleDescriptor>(*ItemClass);
			++Installed;
		}
	}
	if (Installed > 0)
	{
		Source->RemoveFromIndex(SourceIndex, Installed);
		FlushItemState();
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Installed %d x %s by drag and drop"), Installed, *ItemClass->GetName());
	}
	return Installed;
}

void AFPAPowerArmor::Server_RemoveModule_Implementation(int32 SlotIndex)
{
	AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	UFGInventoryComponent* Inventory = Wearer ? Wearer->GetInventory() : nullptr;
	if (!Inventory || !Modules.IsValidIndex(SlotIndex) || !Modules[SlotIndex])
	{
		return;
	}
	const FInventoryStack Stack(1, Modules[SlotIndex]);
	if (!Inventory->HasEnoughSpaceForStack(Stack))
	{
		return;
	}
	Inventory->AddStack(Stack);
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Removed %s from slot %d"), *Modules[SlotIndex]->GetName(), SlotIndex);
	Modules[SlotIndex] = nullptr;
	Energy = FMath::Min(Energy, GetStats().MaxEnergy);
	FlushItemState();
}

// ---------------------------------------------------------------------------------------------------------------------
// Equip and item state

void AFPAPowerArmor::Equip(AFGCharacterPlayer* Character)
{
	Super::Equip(Character);
	// Server RPCs need the suit to be owned by the wearer's connection.
	if (HasAuthority() && Character && GetOwner() != Character)
	{
		SetOwner(Character);
	}
	NormalizeSlots();
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Power armor equipped (energy %.1f / %.1f MJ)"), Energy, GetStats().MaxEnergy);
}

void AFPAPowerArmor::UnEquip()
{
	if (HasAuthority())
	{
		FlushItemState();
	}
	HideAllUi();
	Super::UnEquip();
}

void AFPAPowerArmor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HideAllUi();
	Super::EndPlay(EndPlayReason);
}

void AFPAPowerArmor::LoadFromItemState_Implementation(const FFGDynamicStruct& ItemState)
{
	Super::LoadFromItemState_Implementation(ItemState);

	const FFPAPowerArmorItemState* State = ItemState.GetValuePtr<FFPAPowerArmorItemState>();
	Modules = State ? State->Modules : TArray<TSubclassOf<UFPAModuleDescriptor>>();
	NormalizeSlots();

	// A brand-new suit (Energy < 0) starts empty and charges up.
	const float Stored = State ? State->Energy : -1.f;
	Energy = Stored >= 0.f ? FMath::Min(Stored, GetStats().MaxEnergy) : 0.f;
}

FFGDynamicStruct AFPAPowerArmor::SaveToItemState_Implementation() const
{
	FFPAPowerArmorItemState State;
	State.Energy = Energy;
	State.Modules = Modules;
	return FFGDynamicStruct(State);
}
