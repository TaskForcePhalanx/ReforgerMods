//------------------------------------------------------------------------------------------------
//! Clothing items that can hold other items (the right panel of the arsenal edits their content)
enum TFP_EArsenalContainer
{
	UNIFORM,
	VEST,
	BACKPACK
}

//------------------------------------------------------------------------------------------------
//! One attachment slot of a weapon (optics, muzzle, ...)
class TFP_ArsenalAttachmentSlot
{
	int m_iSlotId;			//!< Slot id in the weapon attachment storage
	string m_sLabel;
	IEntity m_Attached;		//!< Currently attached entity, null if empty
}

//------------------------------------------------------------------------------------------------
//! Shared helpers (client and server) to look at the gear of a character
class TFP_ArsenalGear
{
	//------------------------------------------------------------------------------------------------
	static typename GetContainerArea(TFP_EArsenalContainer container)
	{
		switch (container)
		{
			case TFP_EArsenalContainer.UNIFORM: return LoadoutJacketArea;
			case TFP_EArsenalContainer.VEST: return LoadoutVestArea;
		}

		return LoadoutBackpackArea;
	}

	//------------------------------------------------------------------------------------------------
	static string GetContainerKey(TFP_EArsenalContainer container)
	{
		switch (container)
		{
			case TFP_EArsenalContainer.UNIFORM: return "U";
			case TFP_EArsenalContainer.VEST: return "V";
		}

		return "B";
	}

	//------------------------------------------------------------------------------------------------
	//! \return container for "U", "V", "B" or -1
	static int GetContainerFromKey(string key)
	{
		if (key == "U")
			return TFP_EArsenalContainer.UNIFORM;

		if (key == "V")
			return TFP_EArsenalContainer.VEST;

		if (key == "B")
			return TFP_EArsenalContainer.BACKPACK;

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! \return The clothing entity that is worn in the given area (null if nothing is worn)
	static IEntity GetCloth(IEntity character, typename area)
	{
		if (!character)
			return null;

		SCR_CharacterInventoryStorageComponent characterStorage = SCR_CharacterInventoryStorageComponent.Cast(character.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (!characterStorage)
			return null;

		return characterStorage.GetClothFromArea(area);
	}

	//------------------------------------------------------------------------------------------------
	static IEntity GetContainerEntity(IEntity character, TFP_EArsenalContainer container)
	{
		return GetCloth(character, GetContainerArea(container));
	}

	//------------------------------------------------------------------------------------------------
	//! All storages of a clothing item (uniform pockets, vest pouches, backpack, ...)
	static void GetStorages(IEntity cloth, notnull out array<BaseInventoryStorageComponent> storages)
	{
		storages.Clear();
		if (!cloth)
			return;

		array<Managed> components = {};
		cloth.FindComponents(BaseInventoryStorageComponent, components);
		foreach (Managed component : components)
		{
			BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(component);
			if (storage)
				storages.Insert(storage);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Items that are directly inside the container (not the clothing item itself)
	static void GetContainerItems(IEntity character, TFP_EArsenalContainer container, notnull out array<IEntity> items)
	{
		items.Clear();

		array<BaseInventoryStorageComponent> storages = {};
		GetStorages(GetContainerEntity(character, container), storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			array<IEntity> found = {};
			storage.GetAll(found, false);
			foreach (IEntity item : found)
			{
				if (item && !items.Contains(item))
					items.Insert(item);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GetPrefab(IEntity entity)
	{
		if (!entity || !entity.GetPrefabData())
			return ResourceName.Empty;

		return entity.GetPrefabData().GetPrefabName();
	}

	//------------------------------------------------------------------------------------------------
	//! \return Count per prefab of the items inside the container
	static void CountContainerItems(IEntity character, TFP_EArsenalContainer container, notnull map<ResourceName, int> counts)
	{
		counts.Clear();

		array<IEntity> items = {};
		GetContainerItems(character, container, items);
		foreach (IEntity item : items)
		{
			ResourceName prefab = GetPrefab(item);
			if (prefab.IsEmpty())
				continue;

			counts.Set(prefab, counts.Get(prefab) + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Arsenal category of a weapon (rifle/sniper/MG = primary, pistol = handgun, rocket launcher = launcher)
	static TFP_EArsenalCategory GetWeaponCategory(BaseWeaponComponent weapon)
	{
		switch (weapon.GetWeaponType())
		{
			case EWeaponType.WT_HANDGUN: return TFP_EArsenalCategory.HANDGUN;
			case EWeaponType.WT_ROCKETLAUNCHER: return TFP_EArsenalCategory.LAUNCHER;
		}

		return TFP_EArsenalCategory.PRIMARY;
	}

	//------------------------------------------------------------------------------------------------
	//! Grenades are weapon slots too (type frag/smoke), and must not be mistaken for the primary weapon.
	//! Underbarrel launchers are attachments of the rifle, not a weapon of their own.
	static bool IsSlotWeapon(BaseWeaponComponent weapon)
	{
		switch (weapon.GetWeaponType())
		{
			case EWeaponType.WT_NONE:
			case EWeaponType.WT_FRAGGRENADE:
			case EWeaponType.WT_SMOKEGRENADE:
			case EWeaponType.WT_GRENADELAUNCHER:
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return Weapon the character carries in the slot of the given category (null if none)
	static IEntity GetWeaponOfCategory(IEntity character, TFP_EArsenalCategory category)
	{
		array<IEntity> weapons = {};
		GetWeapons(character, weapons);
		foreach (IEntity weaponEntity : weapons)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(weaponEntity.FindComponent(BaseWeaponComponent));
			if (!weapon || !IsSlotWeapon(weapon))
				continue;

			if (GetWeaponCategory(weapon) == category)
				return weaponEntity;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void GetWeapons(IEntity character, notnull out array<IEntity> weapons)
	{
		weapons.Clear();
		if (!character)
			return;

		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		if (!weaponManager)
			return;

		array<WeaponSlotComponent> slots = {};
		weaponManager.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			IEntity weapon = slot.GetWeaponEntity();
			if (weapon && !weapons.Contains(weapon))
				weapons.Insert(weapon);
		}
	}

	//------------------------------------------------------------------------------------------------
	static BaseInventoryStorageComponent GetAttachmentStorage(IEntity weapon)
	{
		if (!weapon)
			return null;

		return BaseInventoryStorageComponent.Cast(weapon.FindComponent(WeaponAttachmentsStorageComponent));
	}

	//------------------------------------------------------------------------------------------------
	static void GetAttachmentSlots(IEntity weapon, notnull out array<ref TFP_ArsenalAttachmentSlot> outSlots)
	{
		outSlots.Clear();

		BaseInventoryStorageComponent storage = GetAttachmentStorage(weapon);
		if (!storage)
			return;

		for (int i = 0, count = storage.GetSlotsCount(); i < count; i++)
		{
			InventoryStorageSlot slot = storage.GetSlot(i);
			if (!slot)
				continue;

			TFP_ArsenalAttachmentSlot info = new TFP_ArsenalAttachmentSlot();
			info.m_iSlotId = i;
			info.m_Attached = slot.GetAttachedEntity();
			info.m_sLabel = GetAttachmentSlotLabel(slot, i);
			outSlots.Insert(info);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "AttachmentOptics" -> "Optics"
	protected static string GetAttachmentSlotLabel(InventoryStorageSlot slot, int index)
	{
		AttachmentSlotComponent component = AttachmentSlotComponent.Cast(slot.GetParentContainer());
		if (component)
		{
			BaseAttachmentType type = component.GetAttachmentSlotType();
			if (type)
			{
				string name = type.Type().ToString();
				if (name.StartsWith("Attachment") && name.Length() > 10)
					name = name.Substring(10, name.Length() - 10);

				return name;
			}
		}

		return string.Format("Slot %1", index + 1);
	}
}
