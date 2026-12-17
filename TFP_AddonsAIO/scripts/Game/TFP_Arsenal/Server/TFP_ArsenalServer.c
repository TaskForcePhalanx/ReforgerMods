//------------------------------------------------------------------------------------------------
//! Item operations a player can request from a TFP arsenal
enum TFP_EArsenalRequest
{
	EQUIP,	//!< Put the item into its slot, replacing whatever is there (weapons and clothing)
	ADD,	//!< Add one more of the item to the inventory
	REMOVE	//!< Remove one of the item from the inventory
}

//------------------------------------------------------------------------------------------------
//! Server side of the TFP arsenal: validates and executes requests that clients send through
//! SCR_PlayerController (see Network/SCR_PlayerController.c).
class TFP_ArsenalServer
{
	//! Max distance between player and arsenal for item requests (meters)
	static const float MAX_DISTANCE = 10;

	//! Running equip operations, kept alive until their callbacks are done
	protected static ref array<ref TFP_ArsenalEquipOperation> s_aRunningOperations = {};

	//------------------------------------------------------------------------------------------------
	//! \return Arsenal component for a replicated arsenal entity id
	static SCR_ArsenalComponent FindArsenal(RplId arsenalId)
	{
		RplComponent rpl = RplComponent.Cast(Replication.FindItem(arsenalId));
		if (!rpl)
			return null;

		IEntity entity = rpl.GetEntity();
		if (!entity)
			return null;

		return SCR_ArsenalComponent.FindArsenalComponent(entity);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Replication id of the entity that owns the arsenal component (Invalid if none)
	static RplId GetArsenalId(SCR_ArsenalComponent arsenal)
	{
		if (!arsenal)
			return RplId.Invalid();

		IEntity owner = arsenal.GetOwner();
		RplComponent rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
		while (!rpl && owner.GetParent())
		{
			owner = owner.GetParent();
			rpl = RplComponent.Cast(owner.FindComponent(RplComponent));
		}

		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the player currently has full (not limited) Game Master rights
	static bool IsGameMaster(int playerId)
	{
		SCR_EditorManagerCore core = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (!core)
			return false;

		SCR_EditorManagerEntity editorManager = core.GetEditorManager(playerId);
		return editorManager && !editorManager.IsLimited();
	}

	//------------------------------------------------------------------------------------------------
	//! Game Master changes mode/whitelist of an arsenal
	static void HandleConfigRequest(notnull SCR_PlayerController playerController, RplId arsenalId, int mode, array<int> whitelist)
	{
		int playerId = playerController.GetPlayerId();
		if (!IsGameMaster(playerId))
		{
			playerController.TFP_Arsenal_SendFeedback("Only a Game Master can configure the arsenal", false);
			return;
		}

		SCR_ArsenalComponent arsenal = FindArsenal(arsenalId);
		if (!arsenal)
		{
			playerController.TFP_Arsenal_SendFeedback("Arsenal not found", false);
			return;
		}

		if (mode < TFP_EArsenalMode.VANILLA || mode > TFP_EArsenalMode.WHITELIST)
			return;

		array<int> mask = {};
		if (whitelist)
			mask.Copy(whitelist);

		// Never store more mask words than the catalog needs
		TFP_ArsenalCatalog catalog = TFP_ArsenalCatalog.GetInstance();
		if (catalog && mask.Count() > catalog.GetMaskSize())
			mask.Resize(catalog.GetMaskSize());

		arsenal.TFP_SetConfig_S(mode, mask);
		playerController.TFP_Arsenal_SendFeedback("Arsenal saved", true);
		PrintFormat("[TFP_Arsenal] Player %1 set an arsenal to mode %2 (%3 mask words)", playerId, typename.EnumToString(TFP_EArsenalMode, mode), mask.Count());
	}

	//------------------------------------------------------------------------------------------------
	//! Player takes/removes an item
	static void HandleItemRequest(notnull SCR_PlayerController playerController, RplId arsenalId, int catalogIndex, TFP_EArsenalRequest request)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(playerController.GetControlledEntity());
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return;

		SCR_ArsenalComponent arsenal = FindArsenal(arsenalId);
		if (!arsenal || !arsenal.TFP_IsEnabled())
		{
			playerController.TFP_Arsenal_SendFeedback("Arsenal not available", false);
			return;
		}

		if (vector.Distance(character.GetOrigin(), arsenal.GetOwner().GetOrigin()) > MAX_DISTANCE)
		{
			playerController.TFP_Arsenal_SendFeedback("Too far away from the arsenal", false);
			return;
		}

		TFP_ArsenalCatalog catalog = TFP_ArsenalCatalog.GetInstance();
		if (!catalog)
			return;

		TFP_ArsenalCatalogEntry entry = catalog.Get(catalogIndex);
		if (!entry || !arsenal.TFP_IsItemAllowed(catalogIndex))
		{
			playerController.TFP_Arsenal_SendFeedback("Item is not available in this arsenal", false);
			return;
		}

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!manager)
			return;

		switch (request)
		{
			case TFP_EArsenalRequest.EQUIP:
				Equip(playerController, character, manager, entry);
				break;

			case TFP_EArsenalRequest.ADD:
				Add(playerController, manager, entry);
				break;

			case TFP_EArsenalRequest.REMOVE:
				Remove(playerController, manager, entry);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void Add(SCR_PlayerController playerController, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry)
	{
		BaseInventoryStorageComponent storage = manager.FindStorageForResource(entry.m_sPrefab, EStoragePurpose.PURPOSE_DEPOSIT);
		if (!storage)
			storage = manager.FindStorageForResource(entry.m_sPrefab, EStoragePurpose.PURPOSE_ANY);

		if (!storage || !manager.TrySpawnPrefabToStorage(entry.m_sPrefab, storage))
		{
			playerController.TFP_Arsenal_SendFeedback("No space for %1", false, entry.m_sName);
			return;
		}

		playerController.TFP_Arsenal_SendFeedback("Added %1", true, entry.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Remove(SCR_PlayerController playerController, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry)
	{
		SCR_PrefabNamePredicate predicate = new SCR_PrefabNamePredicate();
		predicate.prefabName = entry.m_sPrefab;

		IEntity item = manager.FindItem(predicate, EStoragePurpose.PURPOSE_ANY);
		if (!item)
		{
			playerController.TFP_Arsenal_SendFeedback("You do not carry %1", false, entry.m_sName);
			return;
		}

		if (!manager.TryDeleteItem(item))
		{
			playerController.TFP_Arsenal_SendFeedback("Could not remove %1", false, entry.m_sName);
			return;
		}

		playerController.TFP_Arsenal_SendFeedback("Removed %1", true, entry.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Equip(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry)
	{
		// Not a weapon/clothing item: just add it
		if (!TFP_ArsenalCategoryHelper.IsEquipCategory(entry.m_eCategory))
		{
			Add(playerController, manager, entry);
			return;
		}

		Resource resource = Resource.Load(entry.m_sPrefab);
		if (!resource || !resource.IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = character.GetOrigin() + Vector(0, 1, 0);

		IEntity newItem = GetGame().SpawnEntityPrefab(resource, character.GetWorld(), params);
		if (!newItem)
			return;

		BaseInventoryStorageComponent storage;
		int slotId = -1;
		IEntity oldItem;
		bool moveContents;

		if (!FindTargetSlot(character, manager, newItem, storage, slotId, oldItem, moveContents))
		{
			playerController.TFP_Arsenal_SendFeedback("No slot for %1", false, entry.m_sName);
			RplComponent.DeleteRplEntity(newItem, false);
			return;
		}

		TFP_ArsenalEquipOperation operation = new TFP_ArsenalEquipOperation();
		s_aRunningOperations.Insert(operation);
		operation.Start(playerController, manager, storage, slotId, newItem, oldItem, moveContents, entry.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	//! Find the storage slot the new item goes into and what is currently in it
	protected static bool FindTargetSlot(SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, IEntity newItem, out BaseInventoryStorageComponent storage, out int slotId, out IEntity oldItem, out bool moveContents)
	{
		SCR_CharacterInventoryStorageComponent characterStorage = manager.GetCharacterStorage();
		if (!characterStorage)
			return false;

		// Clothing (helmet, uniform, vest, backpack, ...)
		BaseLoadoutClothComponent cloth = BaseLoadoutClothComponent.Cast(newItem.FindComponent(BaseLoadoutClothComponent));
		if (cloth)
		{
			LoadoutAreaType area = cloth.GetAreaType();
			if (!area)
				return false;

			LoadoutSlotInfo slot = characterStorage.GetSlotFromArea(area.Type());
			if (!slot)
				return false;

			storage = characterStorage;
			slotId = slot.GetID();
			oldItem = slot.GetAttachedEntity();
			moveContents = true;
			return true;
		}

		// Weapons
		BaseWeaponComponent weapon = BaseWeaponComponent.Cast(newItem.FindComponent(BaseWeaponComponent));
		if (weapon)
		{
			BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
			if (!weaponManager)
				return false;

			WeaponSlotComponent slot = FindWeaponSlot(weaponManager, weapon);
			if (!slot)
				return false;

			storage = characterStorage.GetWeaponStorage();
			if (!storage)
				return false;

			slotId = slot.GetWeaponSlotIndex();
			oldItem = slot.GetWeaponEntity();
			moveContents = false;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Pick the weapon slot for a new weapon:
	//! 1. a slot of the same slot type that holds a weapon of the same weapon type (rifle replaces rifle, launcher replaces launcher)
	//! 2. an empty slot of the same slot type
	//! 3. any slot of the same slot type
	protected static WeaponSlotComponent FindWeaponSlot(BaseWeaponManagerComponent weaponManager, BaseWeaponComponent newWeapon)
	{
		array<WeaponSlotComponent> slots = {};
		weaponManager.GetWeaponsSlots(slots);

		string slotType = newWeapon.GetWeaponSlotType();
		bool newIsLauncher = newWeapon.GetWeaponType() == EWeaponType.WT_ROCKETLAUNCHER;

		WeaponSlotComponent emptySlot;
		WeaponSlotComponent anySlot;
		foreach (WeaponSlotComponent slot : slots)
		{
			if (slot.GetWeaponSlotType() != slotType)
				continue;

			if (!anySlot)
				anySlot = slot;

			IEntity current = slot.GetWeaponEntity();
			if (!current)
			{
				if (!emptySlot)
					emptySlot = slot;

				continue;
			}

			BaseWeaponComponent currentWeapon = BaseWeaponComponent.Cast(current.FindComponent(BaseWeaponComponent));
			if (!currentWeapon)
				continue;

			bool currentIsLauncher = currentWeapon.GetWeaponType() == EWeaponType.WT_ROCKETLAUNCHER;
			if (currentIsLauncher == newIsLauncher)
				return slot;
		}

		if (emptySlot)
			return emptySlot;

		return anySlot;
	}

	//------------------------------------------------------------------------------------------------
	static void OnOperationFinished(TFP_ArsenalEquipOperation operation)
	{
		// Delay the release so the callback is not destroyed while it is still executing
		GetGame().GetCallqueue().CallLater(ReleaseOperation, 0, false, operation);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReleaseOperation(TFP_ArsenalEquipOperation operation)
	{
		s_aRunningOperations.RemoveItem(operation);
	}
}

//------------------------------------------------------------------------------------------------
//! Server-side chain of inventory operations to swap an equipped item (ACE3 arsenal behavior):
//! 1. remove the old item from its slot (it drops to the ground)
//! 2. insert the new item into the slot
//! 3. move the contents of the old item (uniform/vest/backpack) into the inventory
//! 4. delete the old item and whatever did not fit
class TFP_ArsenalEquipOperation : ScriptedInventoryOperationCallback
{
	protected static const int STATE_REMOVE_OLD = 0;
	protected static const int STATE_INSERT_NEW = 1;
	protected static const int STATE_MOVE_CONTENTS = 2;
	protected static const int STATE_DONE = 3;

	protected int m_iState;
	protected SCR_PlayerController m_PlayerController;
	protected SCR_InventoryStorageManagerComponent m_Manager;
	protected BaseInventoryStorageComponent m_Storage;
	protected int m_iSlotId;
	protected IEntity m_NewItem;
	protected IEntity m_OldItem;
	protected string m_sItemName; //!< Display name or localization key, translated on the client
	protected ref array<IEntity> m_aContents = {};
	protected int m_iLostItems;

	//------------------------------------------------------------------------------------------------
	void Start(SCR_PlayerController playerController, SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storage, int slotId, IEntity newItem, IEntity oldItem, bool moveContents, string itemName)
	{
		m_PlayerController = playerController;
		m_Manager = manager;
		m_Storage = storage;
		m_iSlotId = slotId;
		m_NewItem = newItem;
		m_OldItem = oldItem;
		m_sItemName = itemName;

		if (m_OldItem && moveContents)
			CollectContents(m_OldItem);

		if (!m_OldItem)
		{
			InsertNew();
			return;
		}

		m_iState = STATE_REMOVE_OLD;
		if (!m_Manager.TryRemoveItemFromStorage(m_OldItem, m_Storage, this))
			Fail("Could not take off the current item");
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnComplete()
	{
		switch (m_iState)
		{
			case STATE_REMOVE_OLD:
				InsertNew();
				break;

			case STATE_INSERT_NEW:
				MoveNextContent();
				break;

			case STATE_MOVE_CONTENTS:
				MoveNextContent();
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnFailed()
	{
		switch (m_iState)
		{
			case STATE_REMOVE_OLD:
				Fail("Could not take off the current item");
				break;

			case STATE_INSERT_NEW:
				RestoreOld();
				Fail("Could not equip %1");
				break;

			case STATE_MOVE_CONTENTS:
				m_iLostItems++;
				MoveNextContent();
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectContents(IEntity item)
	{
		array<Managed> storages = {};
		item.FindComponents(BaseInventoryStorageComponent, storages);
		foreach (Managed managed : storages)
		{
			BaseInventoryStorageComponent itemStorage = BaseInventoryStorageComponent.Cast(managed);
			if (!itemStorage)
				continue;

			array<IEntity> items = {};
			itemStorage.GetAll(items, false);
			foreach (IEntity content : items)
			{
				if (content && !m_aContents.Contains(content))
					m_aContents.Insert(content);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void InsertNew()
	{
		m_iState = STATE_INSERT_NEW;
		if (!m_Manager.TryInsertItemInStorage(m_NewItem, m_Storage, m_iSlotId, this))
		{
			RestoreOld();
			Fail("Could not equip %1");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveNextContent()
	{
		m_iState = STATE_MOVE_CONTENTS;

		while (!m_aContents.IsEmpty())
		{
			IEntity item = m_aContents[0];
			m_aContents.Remove(0);
			if (!item)
				continue;

			BaseInventoryStorageComponent target = m_Manager.FindStorageForItem(item, EStoragePurpose.PURPOSE_DEPOSIT);
			if (!target)
			{
				m_iLostItems++;
				continue;
			}

			// Wait for the callback, it continues with the next item
			if (m_Manager.TryMoveItemToStorage(item, target, -1, this))
				return;

			m_iLostItems++;
		}

		Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void RestoreOld()
	{
		if (m_NewItem)
			RplComponent.DeleteRplEntity(m_NewItem, false);

		m_NewItem = null;

		if (m_OldItem && m_iState != STATE_REMOVE_OLD)
			m_Manager.TryInsertItemInStorage(m_OldItem, m_Storage, m_iSlotId);

		m_OldItem = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish()
	{
		m_iState = STATE_DONE;

		if (m_OldItem)
			RplComponent.DeleteRplEntity(m_OldItem, false);

		string message = "Equipped %1";
		if (m_iLostItems > 0)
			message += string.Format(" (%1 items did not fit and were removed)", m_iLostItems);

		if (m_PlayerController)
			m_PlayerController.TFP_Arsenal_SendFeedback(message, true, m_sItemName);

		TFP_ArsenalServer.OnOperationFinished(this);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fail(string message)
	{
		if (m_iState == STATE_REMOVE_OLD && m_NewItem)
			RplComponent.DeleteRplEntity(m_NewItem, false);

		m_iState = STATE_DONE;

		if (m_PlayerController)
			m_PlayerController.TFP_Arsenal_SendFeedback(message, false, m_sItemName);

		TFP_ArsenalServer.OnOperationFinished(this);
	}
}
