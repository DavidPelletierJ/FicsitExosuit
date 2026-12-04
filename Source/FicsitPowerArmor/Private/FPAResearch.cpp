#include "FPAResearch.h"
#include "FicsitPowerArmorModule.h"
#include "FGSchematicManager.h"
#include "Unlocks/FGUnlock.h"
#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "FicsitPowerArmor"

namespace
{
	/**
	 * The MAM node's data is a Blueprint struct (MAMTree_NodeData_Struct) whose field names carry generated suffixes,
	 * like "Schematic_27_3663A42446FDB4387D0C81AFC23E225B". Find fields by the part before the first underscore.
	 */
	FProperty* FindResearchField(const UStruct* Struct, const TCHAR* Name)
	{
		const FString Prefix = FString(Name) + TEXT("_");
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			if (It->GetName() == Name || It->GetName().StartsWith(Prefix))
			{
				return *It;
			}
		}
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("MAM node data has no field %s in %s"), Name, *Struct->GetName());
		return nullptr;
	}

	/** Writes a grid position into an IntVector2D Blueprint struct (fields X_..., Y_...). */
	void WriteGridPoint(const UScriptStruct* PointStruct, void* PointData, FIntPoint Point)
	{
		if (FIntProperty* X = CastField<FIntProperty>(FindResearchField(PointStruct, TEXT("X"))))
		{
			X->SetPropertyValue_InContainer(PointData, Point.X);
		}
		if (FIntProperty* Y = CastField<FIntProperty>(FindResearchField(PointStruct, TEXT("Y"))))
		{
			Y->SetPropertyValue_InContainer(PointData, Point.Y);
		}
	}

	/** Appends one grid point to an array-of-IntVector2D property. */
	void AddGridPoint(FArrayProperty* ArrayProp, void* Container, FIntPoint Point)
	{
		const FStructProperty* Inner = ArrayProp ? CastField<FStructProperty>(ArrayProp->Inner) : nullptr;
		if (!Inner)
		{
			return;
		}
		FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Container));
		const int32 Index = Helper.AddValue();
		WriteGridPoint(Inner->Struct, Helper.GetRawPtr(Index), Point);
	}

	void KeepResearchObjectAlive(UObject* Object)
	{
		// Hung off class defaults at runtime: see KeepAlive in FPAContent.cpp for why these must be rooted.
		if (Object && !Object->IsRooted())
		{
			Object->AddToRoot();
		}
	}

	template <typename T>
	void SetReflected(UObject* Object, const TCHAR* PropertyName, const T& Value)
	{
		if (FProperty* Prop = Object->GetClass()->FindPropertyByName(PropertyName))
		{
			*Prop->ContainerPtrToValuePtr<T>(Object) = Value;
		}
		else
		{
			UE_LOG(LogFicsitPowerArmor, Error, TEXT("%s has no property %s"), *Object->GetClass()->GetName(), PropertyName);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------

void UFPASchematicPurchasedDependency::SetSchematics(const TArray<TSubclassOf<UFGSchematic>>& Schematics)
{
	mSchematics = Schematics;
	mRequireAllSchematicsToBePurchased = true;
}

// ---------------------------------------------------------------------------------------------------------------------

UFPAResearchSchematic::UFPAResearchSchematic()
{
	mType = ESchematicType::EST_MAM;
	mTechTier = 0;
	mTimeToComplete = 60.f;
}

void UFPAResearchSchematic::SetNameAndDescription(const FText& Name, const FText& Description)
{
	mDisplayName = Name;
	mDescription = Description;
}

void UFPAResearchSchematic::Setup(const TArray<FItemAmount>& Cost, UTexture2D* Icon, UClass* InfoUnlockClass)
{
	mCost = Cost;
	mSmallSchematicIcon = Icon;
	mSchematicIcon.SetResourceObject(Icon);
	mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);

	// The research has no recipe to give; an info-only unlock shows what it does on the MAM's reward card.
	mUnlocks.Reset();
	if (InfoUnlockClass)
	{
		UFGUnlock* Info = NewObject<UFGUnlock>(this, InfoUnlockClass);
		KeepResearchObjectAlive(Info);
		SetReflected(Info, TEXT("mUnlockName"), mDisplayName);
		SetReflected(Info, TEXT("mUnlockDescription"), mDescription);
		SetReflected(Info, TEXT("mUnlockIconBig"), TObjectPtr<UTexture2D>(Icon));
		SetReflected(Info, TEXT("mUnlockIconSmall"), TObjectPtr<UTexture2D>(Icon));
		mUnlocks.Add(Info);
	}

	mSchematicDependencies.Reset();
	if (Parent)
	{
		UFPASchematicPurchasedDependency* Dependency = NewObject<UFPASchematicPurchasedDependency>(this);
		KeepResearchObjectAlive(Dependency);
		Dependency->SetSchematics({ Parent });
		mSchematicDependencies.Add(Dependency);
	}
}

const TArray<TSubclassOf<UFPAResearchSchematic>>& UFPAResearchSchematic::GetAll()
{
	static const TArray<TSubclassOf<UFPAResearchSchematic>> All = {
		UFPAResearch_Actuators1::StaticClass(),
		UFPAResearch_Actuators2::StaticClass(),
		UFPAResearch_Actuators3::StaticClass(),
		UFPAResearch_ZiplineMotors::StaticClass(),
	};
	return All;
}

UFPAResearch_Actuators1::UFPAResearch_Actuators1()
{
	SprintSpeedBonus = 0.1f;
	WalkSpeedBonus = 0.05f;
	TreeCoordinates = FIntPoint(1, 0);
	mTimeToComplete = 60.f;
	SetNameAndDescription(LOCTEXT("Actuators1Name", "Power Armor Actuators Mk.1"),
		LOCTEXT("Actuators1Desc", "Retunes the FICSIT Power Armor's leg actuators.\n\n+10% sprint speed and +5% walking speed while wearing the suit with energy in it."));
}

UFPAResearch_Actuators2::UFPAResearch_Actuators2()
{
	SprintSpeedBonus = 0.1f;
	WalkSpeedBonus = 0.05f;
	TreeCoordinates = FIntPoint(1, 1);
	Parent = UFPAResearch_Actuators1::StaticClass();
	mTimeToComplete = 120.f;
	SetNameAndDescription(LOCTEXT("Actuators2Name", "Power Armor Actuators Mk.2"),
		LOCTEXT("Actuators2Desc", "Stiffer frames let the actuators push harder.\n\nAnother +10% sprint speed and +5% walking speed while wearing the suit with energy in it."));
}

UFPAResearch_Actuators3::UFPAResearch_Actuators3()
{
	SprintSpeedBonus = 0.1f;
	WalkSpeedBonus = 0.05f;
	TreeCoordinates = FIntPoint(1, 2);
	Parent = UFPAResearch_Actuators2::StaticClass();
	mTimeToComplete = 180.f;
	SetNameAndDescription(LOCTEXT("Actuators3Name", "Power Armor Actuators Mk.3"),
		LOCTEXT("Actuators3Desc", "Motor-driven joints for the fastest pioneer FICSIT will insure.\n\nAnother +10% sprint speed and +5% walking speed while wearing the suit with energy in it."));
}

UFPAResearch_ZiplineMotors::UFPAResearch_ZiplineMotors()
{
	ZiplineSpeedBonus = 0.25f;
	TreeCoordinates = FIntPoint(3, 0);
	mTimeToComplete = 60.f;
	SetNameAndDescription(LOCTEXT("ZiplineMotorsName", "Power Armor Zipline Motors"),
		LOCTEXT("ZiplineMotorsDesc", "Routes suit power into your zipline grip.\n\n+25% zipline speed while wearing the suit with energy in it."));
}

// ---------------------------------------------------------------------------------------------------------------------

UFPAResearchTree_PowerArmor::UFPAResearchTree_PowerArmor()
{
	mPreUnlockDisplayName = LOCTEXT("TreePreName", "FICSIT Power Armor");
	mDisplayName = LOCTEXT("TreeName", "FICSIT Power Armor");
	mPreUnlockDescription = LOCTEXT("TreePreDesc", "Complete the FICSIT Power Armor milestone in the HUB to research upgrades for the suit.");
	mPostUnlockDescription = LOCTEXT("TreePostDesc", "Upgrades for the FICSIT Power Armor. They work while you wear the suit and it has energy.");
}

void UFPAResearchTree_PowerArmor::BuildNodes(UClass* NodeClass, UTexture2D* Icon, TSubclassOf<UFGSchematic> UnlockedBy)
{
	mResearchTreeIcon.SetResourceObject(Icon);
	mResearchTreeIcon.ImageSize = FVector2D(256.f, 256.f);

	mUnlockDependencies.Reset();
	if (UnlockedBy)
	{
		UFPASchematicPurchasedDependency* Dependency = NewObject<UFPASchematicPurchasedDependency>(this);
		KeepResearchObjectAlive(Dependency);
		Dependency->SetSchematics({ UnlockedBy });
		mUnlockDependencies.Add(Dependency);
	}

	mNodes.Reset();
	FStructProperty* DataProp = NodeClass ? CastField<FStructProperty>(NodeClass->FindPropertyByName(TEXT("mNodeDataStruct"))) : nullptr;
	if (!DataProp)
	{
		UE_LOG(LogFicsitPowerArmor, Error, TEXT("MAM node class or its mNodeDataStruct is missing; the research tree will be empty"));
		return;
	}
	const UScriptStruct* DataStruct = DataProp->Struct;
	FClassProperty* SchematicProp = CastField<FClassProperty>(FindResearchField(DataStruct, TEXT("Schematic")));
	FStructProperty* CoordinatesProp = CastField<FStructProperty>(FindResearchField(DataStruct, TEXT("Coordinates")));
	FArrayProperty* ParentsProp = CastField<FArrayProperty>(FindResearchField(DataStruct, TEXT("Parents")));
	FMapProperty* RoadsProp = CastField<FMapProperty>(FindResearchField(DataStruct, TEXT("ChildrenAndRoads")));
	if (!SchematicProp || !CoordinatesProp)
	{
		return;
	}

	TMap<UClass*, void*> DataByResearch;
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		const UFPAResearchSchematic* Defaults = Research->GetDefaultObject<UFPAResearchSchematic>();
		UFGResearchTreeNode* Node = NewObject<UFGResearchTreeNode>(this, NodeClass);
		KeepResearchObjectAlive(Node);
		void* Data = DataProp->ContainerPtrToValuePtr<void>(Node);

		SchematicProp->SetObjectPropertyValue_InContainer(Data, Research.Get());
		WriteGridPoint(CoordinatesProp->Struct, CoordinatesProp->ContainerPtrToValuePtr<void>(Data), Defaults->TreeCoordinates);
		if (Defaults->Parent && ParentsProp)
		{
			AddGridPoint(ParentsProp, Data, Defaults->Parent->GetDefaultObject<UFPAResearchSchematic>()->TreeCoordinates);
		}
		DataByResearch.Add(Research.Get(), Data);
		mNodes.Add(Node);
	}

	// Roads: each parent lists its children, with the grid points the connecting line passes through.
	if (RoadsProp)
	{
		const FStructProperty* KeyProp = CastField<FStructProperty>(RoadsProp->KeyProp);
		const FStructProperty* RoadProp = CastField<FStructProperty>(RoadsProp->ValueProp);
		FArrayProperty* PointsProp = RoadProp ? CastField<FArrayProperty>(FindResearchField(RoadProp->Struct, TEXT("Points"))) : nullptr;
		for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
		{
			const UFPAResearchSchematic* Child = Research->GetDefaultObject<UFPAResearchSchematic>();
			void** ParentData = Child->Parent ? DataByResearch.Find(Child->Parent.Get()) : nullptr;
			if (!ParentData || !KeyProp || !RoadProp)
			{
				continue;
			}
			const FIntPoint From = Child->Parent->GetDefaultObject<UFPAResearchSchematic>()->TreeCoordinates;
			FScriptMapHelper Map(RoadsProp, RoadsProp->ContainerPtrToValuePtr<void>(*ParentData));
			const int32 Index = Map.AddDefaultValue_Invalid_NeedsRehash();
			WriteGridPoint(KeyProp->Struct, Map.GetKeyPtr(Index), Child->TreeCoordinates);
			if (PointsProp)
			{
				AddGridPoint(PointsProp, Map.GetValuePtr(Index), From);
				AddGridPoint(PointsProp, Map.GetValuePtr(Index), Child->TreeCoordinates);
			}
			Map.Rehash();
		}
	}
	UE_LOG(LogFicsitPowerArmor, Log, TEXT("MAM research tree built with %d nodes"), mNodes.Num());
}

// ---------------------------------------------------------------------------------------------------------------------

FFPAResearchBonuses FFPAResearchBonuses::Get(const UObject* WorldContext)
{
	FFPAResearchBonuses Bonuses;
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AFGSchematicManager* Manager = World ? AFGSchematicManager::Get(World) : nullptr;
	if (!Manager)
	{
		return Bonuses;
	}
	for (const TSubclassOf<UFPAResearchSchematic>& Research : UFPAResearchSchematic::GetAll())
	{
		if (Manager->IsSchematicPurchased(Research))
		{
			const UFPAResearchSchematic* Defaults = Research->GetDefaultObject<UFPAResearchSchematic>();
			Bonuses.SprintSpeedBonus += Defaults->SprintSpeedBonus;
			Bonuses.WalkSpeedBonus += Defaults->WalkSpeedBonus;
			Bonuses.ZiplineSpeedBonus += Defaults->ZiplineSpeedBonus;
		}
	}
	return Bonuses;
}

#undef LOCTEXT_NAMESPACE
