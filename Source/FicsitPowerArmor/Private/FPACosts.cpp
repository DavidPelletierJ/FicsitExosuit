#include "FPACosts.h"
#include "FPAContent.h"
#include "FPAResearch.h"
#include "FPASettings.h"
#include "FicsitPowerArmorModule.h"
#include "FGSchematicManager.h"
#include "UObject/UObjectHash.h"

namespace
{
	template <typename T>
	struct TBaseCost
	{
		T* Defaults = nullptr;
		TArray<FItemAmount> Cost;
	};

	TArray<TBaseCost<UFPARecipeBase>> BaseRecipeCosts;
	TArray<TBaseCost<UFPASchematic_PowerArmor>> BaseMilestoneCosts;
	TArray<TBaseCost<UFPAResearchSchematic>> BaseResearchCosts;

	/** The level the recipes and research are at now. 0 until the normal costs were noted down. */
	int32 AppliedLevel = 0;

	TArray<FItemAmount> Scale(const TArray<FItemAmount>& Cost, int32 Level)
	{
		TArray<FItemAmount> Scaled = Cost;
		for (FItemAmount& Item : Scaled)
		{
			Item.Amount = FMath::RoundToInt(Item.Amount * FFPASettings::CostFactor(Level));
		}
		return Scaled;
	}

	void NoteBaseCosts()
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(UFPARecipeBase::StaticClass(), Classes);
		for (UClass* Class : Classes)
		{
			UFPARecipeBase* Defaults = Class->GetDefaultObject<UFPARecipeBase>();
			BaseRecipeCosts.Add({ Defaults, Defaults->GetIngredients() });
		}
		for (UClass* Class : { UFPASchematic_PowerArmor::StaticClass(), UFPASchematic_PowerArmorMk2::StaticClass(), UFPASchematic_PowerArmorMk3::StaticClass() })
		{
			BaseMilestoneCosts.Add({ Class->GetDefaultObject<UFPASchematic_PowerArmor>(), UFGSchematic::GetCost(Class) });
		}
		for (const TSubclassOf<UFPAResearchSchematic>& Class : UFPAResearchSchematic::GetAll())
		{
			BaseResearchCosts.Add({ Class->GetDefaultObject<UFPAResearchSchematic>(), UFGSchematic::GetCost(Class) });
		}
	}
}

void FFPACosts::Update(const UWorld* World, int32 CostLevel)
{
	if (AppliedLevel == 0)
	{
		NoteBaseCosts();
		AppliedLevel = FFPASettings::MinLevel;
	}
	if (AppliedLevel != CostLevel)
	{
		AppliedLevel = CostLevel;
		for (const TBaseCost<UFPARecipeBase>& Recipe : BaseRecipeCosts)
		{
			Recipe.Defaults->SetIngredients(Scale(Recipe.Cost, CostLevel));
		}
		for (const TBaseCost<UFPAResearchSchematic>& Entry : BaseResearchCosts)
		{
			Entry.Defaults->SetCost(Scale(Entry.Cost, CostLevel));
		}
		UE_LOG(LogFicsitPowerArmor, Log, TEXT("Costs at %.1fx: %d recipes, %d milestones, %d research"),
			FFPASettings::CostFactor(CostLevel), BaseRecipeCosts.Num(), BaseMilestoneCosts.Num(), BaseResearchCosts.Num());
	}

	// Milestones are paid bit by bit. If the level goes down halfway, an item can already be paid beyond its new cost:
	// it then costs what was paid, so the HUB never sees a negative rest. Looked at each time, as payments come in with
	// the save, after the first update.
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(const_cast<UWorld*>(World));
	for (const TBaseCost<UFPASchematic_PowerArmor>& Milestone : BaseMilestoneCosts)
	{
		const TSubclassOf<UFGSchematic> Class = Milestone.Defaults->GetClass();
		TArray<FItemAmount> Cost = Scale(Milestone.Cost, CostLevel);
		if (Schematics && !Schematics->IsSchematicPurchased(Class))
		{
			for (const FItemAmount& Paid : Schematics->GetPaidOffCostFor(Class))
			{
				if (FItemAmount* Item = Cost.FindByPredicate([&Paid](const FItemAmount& I) { return I.ItemClass == Paid.ItemClass; }))
				{
					Item->Amount = FMath::Max(Item->Amount, Paid.Amount);
				}
			}
		}
		Milestone.Defaults->SetCost(Cost);
	}
}
