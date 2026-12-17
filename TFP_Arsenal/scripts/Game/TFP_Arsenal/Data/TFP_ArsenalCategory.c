//------------------------------------------------------------------------------------------------
//! Categories shown on the left side of the arsenal (ACE3 style)
enum TFP_EArsenalCategory
{
	PRIMARY,
	HANDGUN,
	LAUNCHER,
	HEADGEAR,
	UNIFORM,
	PANTS,
	VEST,
	BACKPACK,
	BOOTS,
	GLOVES,
	AMMO,
	THROWABLE,
	EXPLOSIVE,
	MEDICAL,
	EQUIPMENT,
	ATTACHMENT,
	OTHER
}

//------------------------------------------------------------------------------------------------
//! Static helpers to map vanilla arsenal item types to TFP arsenal categories
class TFP_ArsenalCategoryHelper
{
	//! Order of the category buttons in the menu
	static const ref array<TFP_EArsenalCategory> ORDER = {
		TFP_EArsenalCategory.PRIMARY,
		TFP_EArsenalCategory.HANDGUN,
		TFP_EArsenalCategory.LAUNCHER,
		TFP_EArsenalCategory.HEADGEAR,
		TFP_EArsenalCategory.UNIFORM,
		TFP_EArsenalCategory.PANTS,
		TFP_EArsenalCategory.VEST,
		TFP_EArsenalCategory.BACKPACK,
		TFP_EArsenalCategory.BOOTS,
		TFP_EArsenalCategory.GLOVES,
		TFP_EArsenalCategory.AMMO,
		TFP_EArsenalCategory.THROWABLE,
		TFP_EArsenalCategory.EXPLOSIVE,
		TFP_EArsenalCategory.MEDICAL,
		TFP_EArsenalCategory.EQUIPMENT,
		TFP_EArsenalCategory.ATTACHMENT,
		TFP_EArsenalCategory.OTHER
	};

	//------------------------------------------------------------------------------------------------
	//! \return false if the item should not appear in the arsenal at all (vehicles, mortars, pylons, support stations)
	static bool IsSupported(SCR_EArsenalItemType type, SCR_EArsenalItemMode mode)
	{
		if (type == 0)
			return false;

		int excludedTypes = SCR_EArsenalItemType.MORTARS | SCR_EArsenalItemType.HELICOPTER | SCR_EArsenalItemType.VEHICLE;
		if (type & excludedTypes)
			return false;

		int excludedModes = SCR_EArsenalItemMode.PYLON | SCR_EArsenalItemMode.SUPPORT_STATION;
		if (mode != 0 && (mode & excludedModes) == mode)
			return false;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	static TFP_EArsenalCategory FromArsenalItem(SCR_EArsenalItemType type, SCR_EArsenalItemMode mode)
	{
		// Magazines/rockets are tagged with the weapon type (RIFLE, ROCKET_LAUNCHER, ...) + mode AMMUNITION
		if (mode & SCR_EArsenalItemMode.AMMUNITION)
			return TFP_EArsenalCategory.AMMO;

		if (mode & SCR_EArsenalItemMode.ATTACHMENT || type & SCR_EArsenalItemType.WEAPON_ATTACHMENT)
			return TFP_EArsenalCategory.ATTACHMENT;

		if (type & (SCR_EArsenalItemType.RIFLE | SCR_EArsenalItemType.SNIPER_RIFLE | SCR_EArsenalItemType.MACHINE_GUN))
			return TFP_EArsenalCategory.PRIMARY;

		if (type & SCR_EArsenalItemType.PISTOL)
			return TFP_EArsenalCategory.HANDGUN;

		if (type & SCR_EArsenalItemType.ROCKET_LAUNCHER)
			return TFP_EArsenalCategory.LAUNCHER;

		if (type & SCR_EArsenalItemType.HEADWEAR)
			return TFP_EArsenalCategory.HEADGEAR;

		if (type & SCR_EArsenalItemType.TORSO)
			return TFP_EArsenalCategory.UNIFORM;

		if (type & SCR_EArsenalItemType.LEGS)
			return TFP_EArsenalCategory.PANTS;

		if (type & SCR_EArsenalItemType.VEST_AND_WAIST)
			return TFP_EArsenalCategory.VEST;

		if (type & (SCR_EArsenalItemType.BACKPACK | SCR_EArsenalItemType.RADIO_BACKPACK))
			return TFP_EArsenalCategory.BACKPACK;

		if (type & SCR_EArsenalItemType.FOOTWEAR)
			return TFP_EArsenalCategory.BOOTS;

		if (type & SCR_EArsenalItemType.HANDWEAR)
			return TFP_EArsenalCategory.GLOVES;

		if (type & (SCR_EArsenalItemType.LETHAL_THROWABLE | SCR_EArsenalItemType.NON_LETHAL_THROWABLE))
			return TFP_EArsenalCategory.THROWABLE;

		if (type & SCR_EArsenalItemType.EXPLOSIVES)
			return TFP_EArsenalCategory.EXPLOSIVE;

		if (type & SCR_EArsenalItemType.HEAL)
			return TFP_EArsenalCategory.MEDICAL;

		if (type & SCR_EArsenalItemType.EQUIPMENT)
			return TFP_EArsenalCategory.EQUIPMENT;

		return TFP_EArsenalCategory.OTHER;
	}

	//------------------------------------------------------------------------------------------------
	//! Categories that replace whatever is in the matching slot (one click = equip).
	//! All other categories add one more item to the inventory (+/-).
	static bool IsEquipCategory(TFP_EArsenalCategory category)
	{
		switch (category)
		{
			case TFP_EArsenalCategory.PRIMARY:
			case TFP_EArsenalCategory.HANDGUN:
			case TFP_EArsenalCategory.LAUNCHER:
			case TFP_EArsenalCategory.HEADGEAR:
			case TFP_EArsenalCategory.UNIFORM:
			case TFP_EArsenalCategory.PANTS:
			case TFP_EArsenalCategory.VEST:
			case TFP_EArsenalCategory.BACKPACK:
			case TFP_EArsenalCategory.BOOTS:
			case TFP_EArsenalCategory.GLOVES:
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsWeaponCategory(TFP_EArsenalCategory category)
	{
		return category == TFP_EArsenalCategory.PRIMARY || category == TFP_EArsenalCategory.HANDGUN || category == TFP_EArsenalCategory.LAUNCHER;
	}

	//------------------------------------------------------------------------------------------------
	static string GetLabel(TFP_EArsenalCategory category)
	{
		switch (category)
		{
			case TFP_EArsenalCategory.PRIMARY: return "Primary weapon";
			case TFP_EArsenalCategory.HANDGUN: return "Handgun";
			case TFP_EArsenalCategory.LAUNCHER: return "Launcher";
			case TFP_EArsenalCategory.HEADGEAR: return "Headgear";
			case TFP_EArsenalCategory.UNIFORM: return "Uniform";
			case TFP_EArsenalCategory.PANTS: return "Pants";
			case TFP_EArsenalCategory.VEST: return "Vest";
			case TFP_EArsenalCategory.BACKPACK: return "Backpack";
			case TFP_EArsenalCategory.BOOTS: return "Boots";
			case TFP_EArsenalCategory.GLOVES: return "Gloves";
			case TFP_EArsenalCategory.AMMO: return "Magazines & ammo";
			case TFP_EArsenalCategory.THROWABLE: return "Grenades";
			case TFP_EArsenalCategory.EXPLOSIVE: return "Explosives";
			case TFP_EArsenalCategory.MEDICAL: return "Medical";
			case TFP_EArsenalCategory.EQUIPMENT: return "Equipment";
			case TFP_EArsenalCategory.ATTACHMENT: return "Attachments";
		}

		return "Other";
	}
}
