//------------------------------------------------------------------------------------------------
//! Magazine <-> weapon compatibility, used to show only magazines that fit the carried weapons
class TFP_ArsenalCompatibility
{
	//! Cache: magazine prefab -> magazine well class name ("" = unknown / not a magazine)
	protected static ref map<ResourceName, string> s_mMagazineWells = new map<ResourceName, string>();

	//------------------------------------------------------------------------------------------------
	//! \return Magazine well type of a magazine prefab, read from the prefab data (no entity is spawned)
	static typename GetMagazineWellType(ResourceName prefab)
	{
		string className;
		if (!s_mMagazineWells.Find(prefab, className))
		{
			className = ReadMagazineWellClassName(prefab);
			s_mMagazineWells.Insert(prefab, className);
		}

		if (className.IsEmpty())
			return typename.Empty;

		return className.ToType();
	}

	//------------------------------------------------------------------------------------------------
	protected static string ReadMagazineWellClassName(ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return string.Empty;

		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return string.Empty;

		IEntityComponentSource magazineSource = SCR_BaseContainerTools.FindComponentSource(resource, BaseMagazineComponent);
		if (!magazineSource)
			return string.Empty;

		BaseContainer well = magazineSource.GetObject("MagazineWell");
		if (!well)
			return string.Empty;

		return well.GetClassName();
	}

	//------------------------------------------------------------------------------------------------
	//! Collect the magazine well types of all weapons the character carries in weapon slots
	static void GetCarriedMagazineWells(IEntity character, notnull out array<typename> outWells)
	{
		outWells.Clear();
		if (!character)
			return;

		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		if (!weaponManager)
			return;

		array<WeaponSlotComponent> slots = {};
		weaponManager.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			IEntity weaponEntity = slot.GetWeaponEntity();
			if (!weaponEntity)
				continue;

			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(weaponEntity.FindComponent(BaseWeaponComponent));
			if (!weapon)
				continue;

			array<BaseMuzzleComponent> muzzles = {};
			weapon.GetMuzzlesList(muzzles);
			foreach (BaseMuzzleComponent muzzle : muzzles)
			{
				BaseMagazineWell well = muzzle.GetMagazineWell();
				if (well && !outWells.Contains(well.Type()))
					outWells.Insert(well.Type());
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the magazine fits one of the given wells. Unknown magazines count as compatible.
	static bool IsMagazineCompatible(ResourceName magazinePrefab, notnull array<typename> wells)
	{
		typename magazineWell = GetMagazineWellType(magazinePrefab);
		if (magazineWell == typename.Empty)
			return true;

		foreach (typename well : wells)
		{
			if (magazineWell.IsInherited(well))
				return true;
		}

		return false;
	}
}
