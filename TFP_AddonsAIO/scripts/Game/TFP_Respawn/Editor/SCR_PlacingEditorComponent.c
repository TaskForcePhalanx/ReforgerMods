//------------------------------------------------------------------------------------------------
//! Adds TFP prefabs to the Game Master content browser without overriding the editor mode prefab.
//! The extra prefabs are appended after all vanilla registries, so vanilla prefab IDs stay unchanged.
//! Only the plain Game Master placing component gets them (not Conflict base building etc.).
modded class SCR_PlacingEditorComponentClass
{
	protected static const ref array<ResourceName> TFP_EXTRA_PREFABS = {
		"{24267407C5BB5915}Prefabs/Props/TFP_Respawn/TFP_SquadTeleportTerminal.et"
	};

	//------------------------------------------------------------------------------------------------
	protected bool TFP_HasExtraPrefabs()
	{
		return Type() == SCR_PlacingEditorComponentClass;
	}

	//------------------------------------------------------------------------------------------------
	override ResourceName GetPrefab(int index)
	{
		if (!TFP_HasExtraPrefabs())
			return super.GetPrefab(index);

		int vanillaCount = super.CountPrefabs();
		if (index < vanillaCount)
			return super.GetPrefab(index);

		int extraIndex = index - vanillaCount;
		if (extraIndex < TFP_EXTRA_PREFABS.Count())
			return TFP_EXTRA_PREFABS[extraIndex];

		return ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	override int GetPrefabID(ResourceName prefab)
	{
		int id = super.GetPrefabID(prefab);
		if (id != -1 || !TFP_HasExtraPrefabs())
			return id;

		int extraIndex = TFP_EXTRA_PREFABS.Find(prefab);
		if (extraIndex == -1)
			return -1;

		return super.CountPrefabs() + extraIndex;
	}

	//------------------------------------------------------------------------------------------------
	override int CountPrefabs()
	{
		if (!TFP_HasExtraPrefabs())
			return super.CountPrefabs();

		return super.CountPrefabs() + TFP_EXTRA_PREFABS.Count();
	}

	//------------------------------------------------------------------------------------------------
	override int GetPrefabs(out notnull array<ResourceName> outPrefabs, bool onlyExposed = false)
	{
		super.GetPrefabs(outPrefabs, onlyExposed);

		if (TFP_HasExtraPrefabs())
			outPrefabs.InsertAll(TFP_EXTRA_PREFABS);

		return outPrefabs.Count();
	}
}
