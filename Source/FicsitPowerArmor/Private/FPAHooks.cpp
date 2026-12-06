#include "FPAHooks.h"
#include "FPAPowerArmor.h"
#include "FPAContent.h"
#include "FicsitPowerArmorModule.h"
#include "FGCharacterPlayer.h"
#include "FGCharacterMovementComponent.h"
#include "FGInventoryComponent.h"
#include "FGInventoryComponentEquipment.h"
#include "FGInventoryLibrary.h"
#include "Patching/NativeHookManager.h"

namespace
{
	/** The suit the owner of this inventory is wearing, if Destination is that player's Body equipment slot. */
	AFPAPowerArmor* FindSuitBehindBodySlot(UFGInventoryComponent* Destination)
	{
		AFGCharacterPlayer* Character = Destination ? Cast<AFGCharacterPlayer>(Destination->GetOwner()) : nullptr;
		if (!Character || Destination != Character->GetEquipmentSlot(EEquipmentSlot::ES_BODY))
		{
			return nullptr;
		}
		return Cast<AFPAPowerArmor>(Character->GetEquipmentInSlot(EEquipmentSlot::ES_BODY));
	}

	bool IsModuleStack(UFGInventoryComponent* Source, int32 SourceIndex)
	{
		FInventoryStack Stack;
		if (!Source || !Source->GetStackFromIndex(SourceIndex, Stack) || !Stack.HasItems())
		{
			return false;
		}
		const TSubclassOf<UFGItemDescriptor> ItemClass = Stack.Item.GetItemClass();
		return ItemClass && ItemClass->IsChildOf(UFPAModuleDescriptor::StaticClass());
	}
}

void FFPAHooks::Install()
{
	// Drag and drop in the inventory UI ends up here on the server. Dropping a module onto the worn suit's Body slot
	// would otherwise run the game's move/swap logic, which doesn't know about modules; install it instead.
	// The original call is always cancelled in that case, so the module can never end up in the equipment slot.
	auto BeforeMoveInventoryItem = [](auto& Scope, UFGInventoryComponent* Source, const int32 SourceIndex,
		UFGInventoryComponent* Destination, const int32 DestinationIndex)
	{
		if (!IsModuleStack(Source, SourceIndex))
		{
			return;
		}
		AFPAPowerArmor* Suit = FindSuitBehindBodySlot(Destination);
		if (!Suit)
		{
			return;
		}
		const int32 Installed = Suit->InstallFromInventoryStack(Source, SourceIndex);
		Scope.Override(Installed > 0);
	};
	SUBSCRIBE_METHOD(UFGInventoryLibrary::MoveInventoryItem, BeforeMoveInventoryItem);

	// Sprint Servos and MAM research add to top speed here, on top of whatever the game and other mods work out, instead
	// of writing the walk and sprint speed fields (other mods set those too, and adding to them drifted).
	auto AroundGetMaxSpeed = [](auto& Scope, const UFGCharacterMovementComponent* Movement)
	{
		if (!AFPAPowerArmor::HasSpeedBonus(Movement))
		{
			return;
		}
		const float GameSpeed = Scope(Movement);
		Scope.Override(GameSpeed + AFPAPowerArmor::GetMaxSpeedBonus(Movement, GameSpeed));
	};
	SUBSCRIBE_METHOD_VIRTUAL(UFGCharacterMovementComponent::GetMaxSpeed, GetMutableDefault<UFGCharacterMovementComponent>(), AroundGetMaxSpeed);

	// Keeps the red/purple suit tint on the wearer (see AFPAPowerArmor::UpdateSuitTint).
	AFPAPowerArmor::InstallTintHook();

	// Jetpack Thrusters (see AFPAPowerArmor::InstallJetpackHooks).
	AFPAPowerArmor::InstallJetpackHooks();

	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Hooks installed"));
}
