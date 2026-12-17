//------------------------------------------------------------------------------------------------
//! One item that can appear in the TFP arsenal
class TFP_ArsenalCatalogEntry
{
	int m_iIndex;							//!< Stable index (same on server and all clients with the same mods)
	ResourceName m_sPrefab;
	string m_sName;							//!< Display name (may be a localization key)
	TFP_EArsenalCategory m_eCategory;
	SCR_EArsenalItemType m_eItemType;
	SCR_EArsenalItemMode m_eItemMode;
	ref array<FactionKey> m_aFactionKeys = {};	//!< Factions whose item catalog contains this item (empty = general catalog only)

	//------------------------------------------------------------------------------------------------
	string GetDisplayName()
	{
		string name = WidgetManager.Translate(m_sName);
		if (name.IsEmpty())
			return m_sPrefab;

		return name;
	}

	//------------------------------------------------------------------------------------------------
	bool BelongsToFaction(FactionKey factionKey)
	{
		return m_aFactionKeys.Contains(factionKey);
	}
}

//------------------------------------------------------------------------------------------------
//! List of every arsenal item from all faction item catalogs and the general item catalog,
//! including items added by other mods through their entity catalogs.
//!
//! The list is sorted by prefab name so the index of an item is identical on the server and on
//! every client (as long as everybody runs the same mods). Whitelists are replicated as bitmasks
//! over these indices instead of sending hundreds of prefab names.
class TFP_ArsenalCatalog
{
	protected static ref TFP_ArsenalCatalog s_Instance;

	protected ref array<ref TFP_ArsenalCatalogEntry> m_aEntries = {};
	protected ref map<ResourceName, int> m_mIndexByPrefab = new map<ResourceName, int>();

	//------------------------------------------------------------------------------------------------
	//! \return Catalog, built on first use. Null if the entity catalogs are not available yet.
	static TFP_ArsenalCatalog GetInstance()
	{
		if (s_Instance && !s_Instance.m_aEntries.IsEmpty())
			return s_Instance;

		TFP_ArsenalCatalog catalog = new TFP_ArsenalCatalog();
		if (!catalog.Build())
			return null;

		s_Instance = catalog;
		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	int Count()
	{
		return m_aEntries.Count();
	}

	//------------------------------------------------------------------------------------------------
	TFP_ArsenalCatalogEntry Get(int index)
	{
		if (!m_aEntries.IsIndexValid(index))
			return null;

		return m_aEntries[index];
	}

	//------------------------------------------------------------------------------------------------
	//! \return index of the prefab or -1
	int FindIndex(ResourceName prefab)
	{
		int index;
		if (m_mIndexByPrefab.Find(prefab, index))
			return index;

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Number of 32 bit ints needed for a whitelist bitmask
	int GetMaskSize()
	{
		return (m_aEntries.Count() + 31) / 32;
	}

	//------------------------------------------------------------------------------------------------
	//! Simple checksum so server and client can detect a different mod set (different item order)
	int GetChecksum()
	{
		int checksum = m_aEntries.Count();
		foreach (TFP_ArsenalCatalogEntry entry : m_aEntries)
		{
			checksum = checksum * 31 + entry.m_sPrefab.Length();
		}

		return checksum;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Build()
	{
		SCR_EntityCatalogManagerComponent catalogManager = SCR_EntityCatalogManagerComponent.GetInstance();
		if (!catalogManager)
		{
			Print("[TFP_Arsenal] No SCR_EntityCatalogManagerComponent in this game mode, arsenal catalog is empty", LogLevel.WARNING);
			return false;
		}

		map<ResourceName, ref TFP_ArsenalCatalogEntry> byPrefab = new map<ResourceName, ref TFP_ArsenalCatalogEntry>();

		// General (non-faction) item catalog
		SCR_EntityCatalog generalCatalog = catalogManager.GetEntityCatalogOfType(EEntityCatalogType.ITEM, false);
		if (generalCatalog)
			CollectFromCatalog(generalCatalog, string.Empty, byPrefab);

		// Item catalogs of every faction
		FactionManager factionManager = GetGame().GetFactionManager();
		if (factionManager)
		{
			array<Faction> factions = {};
			factionManager.GetFactionsList(factions);
			foreach (Faction faction : factions)
			{
				SCR_Faction scrFaction = SCR_Faction.Cast(faction);
				if (!scrFaction)
					continue;

				SCR_EntityCatalog factionCatalog = scrFaction.GetFactionEntityCatalogOfType(EEntityCatalogType.ITEM, false);
				if (factionCatalog)
					CollectFromCatalog(factionCatalog, scrFaction.GetFactionKey(), byPrefab);
			}
		}

		AddOwnItems(byPrefab);

		// Deterministic order: sort by prefab name
		array<string> prefabs = {};
		foreach (ResourceName prefab, TFP_ArsenalCatalogEntry entry : byPrefab)
		{
			prefabs.Insert(prefab);
		}

		prefabs.Sort();

		m_aEntries.Clear();
		m_mIndexByPrefab.Clear();
		foreach (string prefab : prefabs)
		{
			TFP_ArsenalCatalogEntry entry = byPrefab.Get(prefab);
			entry.m_iIndex = m_aEntries.Count();
			m_aEntries.Insert(entry);
			m_mIndexByPrefab.Insert(entry.m_sPrefab, entry.m_iIndex);
		}

		PrintFormat("[TFP_Arsenal] Catalog built: %1 items (checksum %2)", m_aEntries.Count(), GetChecksum());
		return !m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! TFP items that are not in any vanilla entity catalog (the vanilla catalogs cannot be extended without
	//! overriding every faction file). They are offered for all factions.
	protected void AddOwnItems(notnull map<ResourceName, ref TFP_ArsenalCatalogEntry> byPrefab)
	{
		AddOwnItem(byPrefab, "{EE13D1EBA6F2C4D2}Prefabs/Items/Medicine/TFP_EpinephrineInjection.et", "Epinephrine Injection");
		AddOwnItem(byPrefab, "{84A2B451E44C0FF4}Prefabs/Items/Medicine/TFP_Painkillers.et", "Painkillers");
	}

	//------------------------------------------------------------------------------------------------
	protected void AddOwnItem(notnull map<ResourceName, ref TFP_ArsenalCatalogEntry> byPrefab, ResourceName prefab, string name)
	{
		if (byPrefab.Contains(prefab) || !TFP_ArsenalCategoryHelper.IsSupported(SCR_EArsenalItemType.HEAL, SCR_EArsenalItemMode.CONSUMABLE))
			return;

		TFP_ArsenalCatalogEntry entry = new TFP_ArsenalCatalogEntry();
		entry.m_sPrefab = prefab;
		entry.m_sName = name;
		entry.m_eItemType = SCR_EArsenalItemType.HEAL;
		entry.m_eItemMode = SCR_EArsenalItemMode.CONSUMABLE;
		entry.m_eCategory = TFP_ArsenalCategoryHelper.FromArsenalItem(entry.m_eItemType, entry.m_eItemMode);

		FactionManager factionManager = GetGame().GetFactionManager();
		if (factionManager)
		{
			array<Faction> factions = {};
			factionManager.GetFactionsList(factions);
			foreach (Faction faction : factions)
			{
				SCR_Faction scrFaction = SCR_Faction.Cast(faction);
				if (scrFaction)
					entry.m_aFactionKeys.Insert(scrFaction.GetFactionKey());
			}
		}

		byPrefab.Insert(prefab, entry);
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectFromCatalog(notnull SCR_EntityCatalog catalog, FactionKey factionKey, notnull map<ResourceName, ref TFP_ArsenalCatalogEntry> byPrefab)
	{
		array<SCR_EntityCatalogEntry> catalogEntries = {};
		array<SCR_BaseEntityCatalogData> dataList = {};
		catalog.GetEntityListWithData(SCR_ArsenalItem, catalogEntries, dataList);

		for (int i = 0, count = catalogEntries.Count(); i < count; i++)
		{
			SCR_EntityCatalogEntry catalogEntry = catalogEntries[i];
			SCR_ArsenalItem arsenalItem = SCR_ArsenalItem.Cast(dataList[i]);
			if (!catalogEntry || !arsenalItem)
				continue;

			ResourceName prefab = catalogEntry.GetPrefab();
			if (prefab.IsEmpty())
				continue;

			SCR_EArsenalItemType type = arsenalItem.GetItemType();
			SCR_EArsenalItemMode mode = arsenalItem.GetItemMode();
			if (!TFP_ArsenalCategoryHelper.IsSupported(type, mode))
				continue;

			TFP_ArsenalCatalogEntry entry = byPrefab.Get(prefab);
			if (!entry)
			{
				entry = new TFP_ArsenalCatalogEntry();
				entry.m_sPrefab = prefab;
				entry.m_sName = catalogEntry.GetEntityName();
				if (entry.m_sName.IsEmpty())
					entry.m_sName = GetNameFromPrefabPath(prefab);

				entry.m_eItemType = type;
				entry.m_eItemMode = mode;
				entry.m_eCategory = TFP_ArsenalCategoryHelper.FromArsenalItem(type, mode);
				byPrefab.Insert(prefab, entry);
			}

			if (!factionKey.IsEmpty() && !entry.m_aFactionKeys.Contains(factionKey))
				entry.m_aFactionKeys.Insert(factionKey);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! "{GUID}Prefabs/Weapons/Rifles/M16/Rifle_M16A2.et" -> "Rifle_M16A2"
	protected static string GetNameFromPrefabPath(ResourceName prefab)
	{
		string path = prefab;
		int slash = path.LastIndexOf("/");
		if (slash >= 0)
			path = path.Substring(slash + 1, path.Length() - slash - 1);

		if (path.EndsWith(".et"))
			path = path.Substring(0, path.Length() - 3);

		return path;
	}
}
