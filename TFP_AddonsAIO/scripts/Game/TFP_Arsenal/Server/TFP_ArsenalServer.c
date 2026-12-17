//------------------------------------------------------------------------------------------------
//! Item operations a player can request from a TFP arsenal
enum TFP_EArsenalRequest
{
	EQUIP,	//!< Put the item into its slot, replacing whatever is there (weapons and clothing)
	ADD,	//!< Add one more of the item to the inventory
	REMOVE,	//!< Remove one of the item from the inventory
	ADD_TO_CONTAINER,		//!< Add one to a worn container (target = TFP_EArsenalContainer)
	REMOVE_FROM_CONTAINER,	//!< Remove one from a worn container (target = TFP_EArsenalContainer)
	ATTACH,					//!< Attach to a weapon (target = TFP_EArsenalCategory of the weapon, slot = attachment slot id)
	DETACH					//!< Remove the attachment in that slot (catalogIndex is ignored)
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

	//! Running loadout applications
	protected static ref array<ref TFP_ArsenalLoadoutApplier> s_aLoadoutAppliers = {};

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
	//! Player takes/removes an item.
	//! \param[in] target container (ADD_TO_CONTAINER/REMOVE_FROM_CONTAINER) or weapon category (ATTACH/DETACH)
	//! \param[in] slot attachment slot id (ATTACH/DETACH)
	static void HandleItemRequest(notnull SCR_PlayerController playerController, RplId arsenalId, int catalogIndex, TFP_EArsenalRequest request, int target, int slot)
	{
		SCR_ChimeraCharacter character;
		SCR_ArsenalComponent arsenal;
		SCR_InventoryStorageManagerComponent manager;
		if (!CheckUser(playerController, arsenalId, character, arsenal, manager))
			return;

		if (request == TFP_EArsenalRequest.DETACH)
		{
			Detach(playerController, character, manager, target, slot);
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

			case TFP_EArsenalRequest.ADD_TO_CONTAINER:
				AddToContainer(playerController, character, manager, entry, target);
				break;

			case TFP_EArsenalRequest.REMOVE_FROM_CONTAINER:
				RemoveFromContainer(playerController, character, manager, entry, target);
				break;

			case TFP_EArsenalRequest.ATTACH:
				Attach(playerController, character, manager, entry, target, slot);
				break;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Common checks for every player request: alive character, enabled arsenal in reach
	static bool CheckUser(notnull SCR_PlayerController playerController, RplId arsenalId, out SCR_ChimeraCharacter character, out SCR_ArsenalComponent arsenal, out SCR_InventoryStorageManagerComponent manager)
	{
		character = SCR_ChimeraCharacter.Cast(playerController.GetControlledEntity());
		if (!character)
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		arsenal = FindArsenal(arsenalId);
		if (!arsenal || !arsenal.TFP_IsEnabled())
		{
			playerController.TFP_Arsenal_SendFeedback("Arsenal not available", false);
			return false;
		}

		if (vector.Distance(character.GetOrigin(), arsenal.GetOwner().GetOrigin()) > MAX_DISTANCE)
		{
			playerController.TFP_Arsenal_SendFeedback("Too far away from the arsenal", false);
			return false;
		}

		manager = SCR_InventoryStorageManagerComponent.Cast(character.FindComponent(SCR_InventoryStorageManagerComponent));
		return manager != null;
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

		TFP_ArsenalEquipOperation operation = PrepareEquip(playerController, character, manager, entry, false);
		if (operation)
			operation.Run();
	}

	//------------------------------------------------------------------------------------------------
	//! Spawn the item and prepare (not start) the operation that puts it into its slot.
	//! \return null if the item cannot be equipped. Call Run() on the result.
	static TFP_ArsenalEquipOperation PrepareEquip(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry, bool silent)
	{
		if (!TFP_ArsenalCategoryHelper.IsEquipCategory(entry.m_eCategory))
			return null;

		IEntity newItem = SpawnNearby(character, entry.m_sPrefab);
		if (!newItem)
			return null;

		BaseInventoryStorageComponent storage;
		int slotId = -1;
		IEntity oldItem;
		bool moveContents;

		if (!FindTargetSlot(character, manager, newItem, storage, slotId, oldItem, moveContents))
		{
			if (!silent)
				playerController.TFP_Arsenal_SendFeedback("No slot for %1", false, entry.m_sName);

			RplComponent.DeleteRplEntity(newItem, false);
			return null;
		}

		TFP_ArsenalEquipOperation operation = new TFP_ArsenalEquipOperation();
		s_aRunningOperations.Insert(operation);
		operation.Init(playerController, manager, storage, slotId, newItem, oldItem, moveContents, entry.m_sName, silent);
		return operation;
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity SpawnNearby(IEntity character, ResourceName prefab)
	{
		if (prefab.IsEmpty())
			return null;

		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = character.GetOrigin() + Vector(0, 1, 0);

		return GetGame().SpawnEntityPrefab(resource, character.GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	//! Add one item to a worn container. \return true on success
	static bool AddToContainerSilent(SCR_InventoryStorageManagerComponent manager, IEntity character, ResourceName prefab, int container, int count = 1)
	{
		if (container < 0 || container > TFP_EArsenalContainer.BACKPACK)
			return false;

		array<BaseInventoryStorageComponent> storages = {};
		TFP_ArsenalGear.GetStorages(TFP_ArsenalGear.GetContainerEntity(character, container), storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!manager.CanInsertResourceInStorage(prefab, storage))
				continue;

			if (manager.TrySpawnPrefabToStorage(prefab, storage, -1, EStoragePurpose.PURPOSE_ANY, null, count))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddToContainer(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry, int container)
	{
		if (!TFP_ArsenalGear.GetContainerEntity(character, container))
		{
			playerController.TFP_Arsenal_SendFeedback("You do not wear that container", false);
			return;
		}

		if (!AddToContainerSilent(manager, character, entry.m_sPrefab, container))
		{
			playerController.TFP_Arsenal_SendFeedback("No space for %1", false, entry.m_sName);
			return;
		}

		playerController.TFP_Arsenal_SendFeedback("Added %1", true, entry.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	protected static void RemoveFromContainer(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry, int container)
	{
		array<IEntity> items = {};
		TFP_ArsenalGear.GetContainerItems(character, container, items);
		foreach (IEntity item : items)
		{
			if (TFP_ArsenalGear.GetPrefab(item) != entry.m_sPrefab)
				continue;

			if (manager.TryDeleteItem(item))
				playerController.TFP_Arsenal_SendFeedback("Removed %1", true, entry.m_sName);
			else
				playerController.TFP_Arsenal_SendFeedback("Could not remove %1", false, entry.m_sName);

			return;
		}

		playerController.TFP_Arsenal_SendFeedback("%1 is not in that container", false, entry.m_sName);
	}

	//------------------------------------------------------------------------------------------------
	//! Attach an item to the weapon of the given category.
	protected static void Attach(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, TFP_ArsenalCatalogEntry entry, int weaponCategory, int slotId)
	{
		TFP_ArsenalEquipOperation operation = PrepareAttach(playerController, character, manager, TFP_ArsenalGear.GetWeaponOfCategory(character, weaponCategory), entry, slotId, false);
		if (operation)
			operation.Run();
	}

	//------------------------------------------------------------------------------------------------
	//! \return prepared (not started) operation that attaches the item, or null if it does not fit
	static TFP_ArsenalEquipOperation PrepareAttach(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, IEntity weapon, TFP_ArsenalCatalogEntry entry, int slotId, bool silent)
	{
		BaseInventoryStorageComponent storage = TFP_ArsenalGear.GetAttachmentStorage(weapon);
		if (!storage || !storage.GetSlot(slotId))
		{
			if (!silent)
				playerController.TFP_Arsenal_SendFeedback("No weapon to attach to", false);

			return null;
		}

		if (!manager.CanInsertResourceInStorage(entry.m_sPrefab, storage, slotId))
		{
			if (!silent)
				playerController.TFP_Arsenal_SendFeedback("%1 does not fit there", false, entry.m_sName);

			return null;
		}

		IEntity newItem = SpawnNearby(character, entry.m_sPrefab);
		if (!newItem)
			return null;

		TFP_ArsenalEquipOperation operation = new TFP_ArsenalEquipOperation();
		s_aRunningOperations.Insert(operation);
		operation.Init(playerController, manager, storage, slotId, newItem, storage.GetSlot(slotId).GetAttachedEntity(), false, entry.m_sName, silent);
		return operation;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Detach(SCR_PlayerController playerController, SCR_ChimeraCharacter character, SCR_InventoryStorageManagerComponent manager, int weaponCategory, int slotId)
	{
		BaseInventoryStorageComponent storage = TFP_ArsenalGear.GetAttachmentStorage(TFP_ArsenalGear.GetWeaponOfCategory(character, weaponCategory));
		if (!storage || !storage.GetSlot(slotId))
			return;

		IEntity attached = storage.GetSlot(slotId).GetAttachedEntity();
		if (!attached)
			return;

		if (manager.TryDeleteItem(attached))
			playerController.TFP_Arsenal_SendFeedback("Attachment removed", true);
		else
			playerController.TFP_Arsenal_SendFeedback("Could not remove the attachment", false);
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
	//! Player loads a loadout (lines come from the client: validated here)
	static void HandleLoadoutApply(notnull SCR_PlayerController playerController, RplId arsenalId, string name, array<string> lines)
	{
		SCR_ChimeraCharacter character;
		SCR_ArsenalComponent arsenal;
		SCR_InventoryStorageManagerComponent manager;
		if (!CheckUser(playerController, arsenalId, character, arsenal, manager))
			return;

		TFP_ArsenalCatalog catalog = TFP_ArsenalCatalog.GetInstance();
		if (!catalog)
			return;

		if (!TFP_ArsenalLoadout.Validate(lines))
		{
			playerController.TFP_Arsenal_SendFeedback("Invalid loadout", false);
			return;
		}

		TFP_ArsenalLoadoutApplier applier = new TFP_ArsenalLoadoutApplier();
		s_aLoadoutAppliers.Insert(applier);
		applier.Start(playerController, character, manager, arsenal, catalog, TFP_ArsenalLoadout.SanitizeName(name), lines);
	}

	//------------------------------------------------------------------------------------------------
	static void OnLoadoutApplierFinished(TFP_ArsenalLoadoutApplier applier)
	{
		GetGame().GetCallqueue().CallLater(ReleaseApplier, 0, false, applier);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ReleaseApplier(TFP_ArsenalLoadoutApplier applier)
	{
		s_aLoadoutAppliers.RemoveItem(applier);
	}

	//------------------------------------------------------------------------------------------------
	//! Player shares a loadout with everybody on the server
	static void HandleShare(notnull SCR_PlayerController playerController, string name, array<string> lines)
	{
		int playerId = playerController.GetPlayerId();
		string author = GetGame().GetPlayerManager().GetPlayerName(playerId);
		if (!TFP_SharedLoadouts.Add_S(author, playerId, name, lines))
		{
			playerController.TFP_Arsenal_SendFeedback("Could not share the loadout", false);
			return;
		}

		playerController.TFP_Arsenal_SendFeedback("Loadout shared with the server", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Only the author or a Game Master can remove a shared loadout
	static void HandleSharedDelete(notnull SCR_PlayerController playerController, int id)
	{
		TFP_ArsenalLoadout loadout = TFP_SharedLoadouts.FindServer(id);
		if (!loadout)
			return;

		int playerId = playerController.GetPlayerId();
		if (loadout.m_iAuthorPlayerId != playerId && !IsGameMaster(playerId))
		{
			playerController.TFP_Arsenal_SendFeedback("Only the author or a Game Master can remove this loadout", false);
			return;
		}

		TFP_SharedLoadouts.Remove_S(id);
		playerController.TFP_Arsenal_SendFeedback("Shared loadout removed", true);
		playerController.TFP_Arsenal_SendSharedList();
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
	protected bool m_bSilent;
	protected bool m_bMoveContents;

	//! Invoked once when the operation is over (true = item equipped)
	ref ScriptInvokerBool m_OnFinished = new ScriptInvokerBool();

	//------------------------------------------------------------------------------------------------
	void Init(SCR_PlayerController playerController, SCR_InventoryStorageManagerComponent manager, BaseInventoryStorageComponent storage, int slotId, IEntity newItem, IEntity oldItem, bool moveContents, string itemName, bool silent)
	{
		m_PlayerController = playerController;
		m_Manager = manager;
		m_Storage = storage;
		m_iSlotId = slotId;
		m_NewItem = newItem;
		m_OldItem = oldItem;
		m_sItemName = itemName;
		m_bSilent = silent;
		m_bMoveContents = moveContents;
	}

	//------------------------------------------------------------------------------------------------
	void Run()
	{
		if (m_OldItem && m_bMoveContents)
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

		if (m_PlayerController && !m_bSilent)
			m_PlayerController.TFP_Arsenal_SendFeedback(message, true, m_sItemName);

		m_OnFinished.Invoke(true);
		TFP_ArsenalServer.OnOperationFinished(this);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fail(string message)
	{
		if (m_iState == STATE_REMOVE_OLD && m_NewItem)
			RplComponent.DeleteRplEntity(m_NewItem, false);

		m_iState = STATE_DONE;

		if (m_PlayerController && !m_bSilent)
			m_PlayerController.TFP_Arsenal_SendFeedback(message, false, m_sItemName);

		m_OnFinished.Invoke(false);
		TFP_ArsenalServer.OnOperationFinished(this);
	}
}
