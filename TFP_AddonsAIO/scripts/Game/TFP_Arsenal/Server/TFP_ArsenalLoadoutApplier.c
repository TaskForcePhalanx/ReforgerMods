//------------------------------------------------------------------------------------------------
//! Server: puts a loadout on a character in three phases, each waiting for the inventory operations:
//!   1. clothing and weapons (replaces what is worn, old container content is moved to the inventory)
//!   2. weapon attachments
//!   3. content of uniform / vest / backpack (the listed containers are emptied first)
//! Items that are not in the arsenal's whitelist or do not fit are skipped and counted.
class TFP_ArsenalLoadoutApplier
{
	protected static const int DELAY_OPERATION = 150;
	protected static const int DELAY_PHASE = 500;

	protected SCR_PlayerController m_PlayerController;
	protected SCR_ChimeraCharacter m_Character;
	protected SCR_InventoryStorageManagerComponent m_Manager;
	protected SCR_ArsenalComponent m_Arsenal;
	protected TFP_ArsenalCatalog m_Catalog;
	protected string m_sName;

	protected ref array<ResourceName> m_aEquip = {};
	protected ref array<ResourceName> m_aAttachWeapon = {};
	protected ref array<ResourceName> m_aAttachItem = {};
	protected ref array<int> m_aContainers = {};
	protected ref array<int> m_aContentContainer = {};
	protected ref array<ResourceName> m_aContentPrefab = {};
	protected ref array<int> m_aContentCount = {};

	protected int m_iSkipped;
	protected bool m_bEquipPhase = true;

	//------------------------------------------------------------------------------------------------
	//! \param[in] lines loadout lines, must already be validated
	void Start(notnull SCR_PlayerController playerController, notnull SCR_ChimeraCharacter character, notnull SCR_InventoryStorageManagerComponent manager, notnull SCR_ArsenalComponent arsenal, notnull TFP_ArsenalCatalog catalog, string name, notnull array<string> lines)
	{
		m_PlayerController = playerController;
		m_Character = character;
		m_Manager = manager;
		m_Arsenal = arsenal;
		m_Catalog = catalog;
		m_sName = name;

		foreach (string line : lines)
		{
			array<string> parts = {};
			line.Split("|", parts, false);

			if (parts[0] == "E")
			{
				m_aEquip.Insert(parts[1]);
			}
			else if (parts[0] == "A")
			{
				m_aAttachWeapon.Insert(parts[1]);
				m_aAttachItem.Insert(parts[2]);
			}
			else if (parts[0] == "C")
			{
				int container = TFP_ArsenalGear.GetContainerFromKey(parts[1]);
				if (!m_aContainers.Contains(container))
					m_aContainers.Insert(container);

				if (!parts[2].IsEmpty())
				{
					m_aContentContainer.Insert(container);
					m_aContentPrefab.Insert(parts[2]);
					m_aContentCount.Insert(parts[3].ToInt());
				}
			}
		}

		NextEquip();
	}

	//------------------------------------------------------------------------------------------------
	//! \return catalog entry if the prefab exists and the arsenal offers it
	protected TFP_ArsenalCatalogEntry GetAllowedEntry(ResourceName prefab)
	{
		int index = m_Catalog.FindIndex(prefab);
		if (index < 0 || !m_Arsenal.TFP_IsItemAllowed(index))
			return null;

		return m_Catalog.Get(index);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanContinue()
	{
		if (!m_Character || !m_Manager || !m_PlayerController)
			return false;

		CharacterControllerComponent controller = m_Character.GetCharacterController();
		return controller && controller.GetLifeState() == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	protected void NextEquip()
	{
		if (!CanContinue())
		{
			Release();
			return;
		}

		while (!m_aEquip.IsEmpty())
		{
			ResourceName prefab = m_aEquip[0];
			m_aEquip.Remove(0);

			TFP_ArsenalCatalogEntry entry = GetAllowedEntry(prefab);
			if (!entry)
			{
				m_iSkipped++;
				continue;
			}

			TFP_ArsenalEquipOperation operation = TFP_ArsenalServer.PrepareEquip(m_PlayerController, m_Character, m_Manager, entry, true);
			if (!operation)
			{
				m_iSkipped++;
				continue;
			}

			operation.m_OnFinished.Insert(OnOperationFinished);
			operation.Run();
			return;
		}

		m_bEquipPhase = false;
		GetGame().GetCallqueue().CallLater(NextAttachment, DELAY_PHASE);
	}

	//------------------------------------------------------------------------------------------------
	protected void NextAttachment()
	{
		if (!CanContinue())
		{
			Release();
			return;
		}

		while (!m_aAttachItem.IsEmpty())
		{
			ResourceName weaponPrefab = m_aAttachWeapon[0];
			ResourceName attachmentPrefab = m_aAttachItem[0];
			m_aAttachWeapon.Remove(0);
			m_aAttachItem.Remove(0);

			TFP_ArsenalCatalogEntry entry = GetAllowedEntry(attachmentPrefab);
			TFP_ArsenalEquipOperation operation = null;
			if (entry)
				operation = PrepareAttachment(weaponPrefab, entry);

			if (!operation)
			{
				m_iSkipped++;
				continue;
			}

			operation.m_OnFinished.Insert(OnOperationFinished);
			operation.Run();
			return;
		}

		GetGame().GetCallqueue().CallLater(ClearContainers, DELAY_PHASE);
	}

	//------------------------------------------------------------------------------------------------
	//! Find the weapon with the given prefab and a slot the attachment fits into
	protected TFP_ArsenalEquipOperation PrepareAttachment(ResourceName weaponPrefab, TFP_ArsenalCatalogEntry entry)
	{
		array<IEntity> weapons = {};
		TFP_ArsenalGear.GetWeapons(m_Character, weapons);
		foreach (IEntity weapon : weapons)
		{
			if (TFP_ArsenalGear.GetPrefab(weapon) != weaponPrefab)
				continue;

			BaseInventoryStorageComponent storage = TFP_ArsenalGear.GetAttachmentStorage(weapon);
			if (!storage)
				continue;

			array<ref TFP_ArsenalAttachmentSlot> slots = {};
			TFP_ArsenalGear.GetAttachmentSlots(weapon, slots);
			foreach (TFP_ArsenalAttachmentSlot slot : slots)
			{
				if (TFP_ArsenalGear.GetPrefab(slot.m_Attached) == entry.m_sPrefab)
					return null;

				if (!m_Manager.CanInsertResourceInStorage(entry.m_sPrefab, storage, slot.m_iSlotId))
					continue;

				return TFP_ArsenalServer.PrepareAttach(m_PlayerController, m_Character, m_Manager, weapon, entry, slot.m_iSlotId, true);
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnOperationFinished(bool success)
	{
		if (!success)
			m_iSkipped++;

		if (m_bEquipPhase)
			GetGame().GetCallqueue().CallLater(NextEquip, DELAY_OPERATION);
		else
			GetGame().GetCallqueue().CallLater(NextAttachment, DELAY_OPERATION);
	}

	//------------------------------------------------------------------------------------------------
	//! Empty the containers the loadout describes, so the result matches the loadout exactly
	protected void ClearContainers()
	{
		if (!CanContinue())
		{
			Release();
			return;
		}

		foreach (int container : m_aContainers)
		{
			array<IEntity> items = {};
			TFP_ArsenalGear.GetContainerItems(m_Character, container, items);
			foreach (IEntity item : items)
			{
				m_Manager.TryDeleteItem(item);
			}
		}

		GetGame().GetCallqueue().CallLater(FillContainers, DELAY_PHASE);
	}

	//------------------------------------------------------------------------------------------------
	protected void FillContainers()
	{
		if (!CanContinue())
		{
			Release();
			return;
		}

		for (int i = 0, count = m_aContentPrefab.Count(); i < count; i++)
		{
			TFP_ArsenalCatalogEntry entry = GetAllowedEntry(m_aContentPrefab[i]);
			if (!entry)
			{
				m_iSkipped += m_aContentCount[i];
				continue;
			}

			// Spawn one by one so a full container only loses the items that do not fit
			for (int n = 0; n < m_aContentCount[i]; n++)
			{
				if (!TFP_ArsenalServer.AddToContainerSilent(m_Manager, m_Character, entry.m_sPrefab, m_aContentContainer[i]))
					m_iSkipped++;
			}
		}

		string message = "Loadout \"" + m_sName + "\" applied";
		bool success = true;
		if (m_iSkipped > 0)
		{
			message += string.Format(" (%1 items skipped: not allowed here or no space)", m_iSkipped);
			success = false;
		}

		m_PlayerController.TFP_Arsenal_SendFeedback(message, success);
		Release();
	}

	//------------------------------------------------------------------------------------------------
	protected void Release()
	{
		TFP_ArsenalServer.OnLoadoutApplierFinished(this);
	}
}
