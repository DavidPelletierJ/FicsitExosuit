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
#include "FGRecipeManager.h"
#include "FGSchematicManager.h"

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
		if (!Suit || !Suit->HasAuthority())
		{
			// Only the server installs modules. On a joined player's machine, leave the game's own handling alone.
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

	// Boost Jets in flight: while a dash runs, it moves the wearer instead of the game's flying or Hoverpack physics.
	auto BeforeStartNewPhysics = [](auto& Scope, UFGCharacterMovementComponent* Movement, float DeltaTime, int32 Iterations)
	{
		if (AFPAPowerArmor::TickFlightDash(Movement, DeltaTime))
		{
			Scope.Cancel();
		}
	};
	SUBSCRIBE_METHOD_VIRTUAL(UFGCharacterMovementComponent::StartNewPhysics, GetMutableDefault<UFGCharacterMovementComponent>(), BeforeStartNewPhysics);

	// Keeps the red/purple suit tint on the wearer (see AFPAPowerArmor::UpdateSuitTint).
	AFPAPowerArmor::InstallTintHook();

	// Jetpack Thrusters (see AFPAPowerArmor::InstallJetpackHooks).
	AFPAPowerArmor::InstallJetpackHooks();

	// The HUB lights a tier tab while any of its milestones is unbought, even one still waiting for its requirement. Our
	// Tier 5 Mk.2 milestone waits for the Tier 2 one (and Tier 7 Mk.3 for Mk.2), so it lit the tab for players who had
	// finished it: leave a waiting one out.
	SUBSCRIBE_METHOD(AFGSchematicManager::GetTechTierState,
		[](auto& Scope, const AFGSchematicManager* Manager, int32 Tier)
		{
			if (Scope(Manager, Tier) != ETechTierState::ETTS_Available)
			{
				return;
			}
			TArray<TSubclassOf<UFGSchematic>> Schematics;
			Manager->GetHubSchematicsForTier(Tier, Schematics);
			for (const TSubclassOf<UFGSchematic>& Schematic : Schematics)
			{
				const bool bWaiting = (Schematic == UFPASchematic_PowerArmorMk2::StaticClass() || Schematic == UFPASchematic_PowerArmorMk3::StaticClass())
					&& !UFGSchematic::AreSchematicDependenciesMet(Schematic, const_cast<AFGSchematicManager*>(Manager));
				if (!bWaiting && !Manager->IsSchematicPurchased(Schematic))
				{
					return;  // something real left to buy
				}
			}
			Scope.Override(ETechTierState::ETTS_FullyPurchased);
		});

	// Modules that wait for later game content unlock once the player has what they need (see FFPAContent::UnlockLateModules).
	SUBSCRIBE_METHOD_AFTER(AFGRecipeManager::AddAvailableRecipe,
		[](AFGRecipeManager* Recipes, TSubclassOf<UFGRecipe> Recipe) { FFPAContent::UnlockLateModules(Recipes, true); });
	SUBSCRIBE_METHOD_AFTER(AFGRecipeManager::AddAvailableRecipes,
		[](AFGRecipeManager* Recipes, TArray<TSubclassOf<UFGRecipe>> Added) { FFPAContent::UnlockLateModules(Recipes, true); });
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGRecipeManager::PostLoadGame_Implementation, GetMutableDefault<AFGRecipeManager>(),
		[](AFGRecipeManager* Recipes, int32 SaveVersion, int32 GameVersion) { FFPAContent::UnlockLateModules(Recipes, false); });

	UE_LOG(LogFicsitPowerArmor, Log, TEXT("Hooks installed"));
}
