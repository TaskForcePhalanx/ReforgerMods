//------------------------------------------------------------------------------------------------
//! Click handler for the X button in the top right corner of the menu
class TFP_ArsenalMenuCloseHandler : ScriptedWidgetEventHandler
{
	TFP_ArsenalMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button == 0 && m_Menu)
			m_Menu.Close();

		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! ACE3 style arsenal.
//!
//! Player mode (opened with "Open Arsenal" on an arsenal box in TFP mode):
//!   left: categories, middle: items of the category (click = equip / add, "-" = remove),
//!   right: 3D preview of the own character (drag with the mouse to rotate, wheel to zoom)
//!
//! Editor mode (Game Master, context action "TFP Arsenal" on an arsenal box):
//!   same layout, but clicking an item toggles it in the whitelist. Toolbar with mode and presets.
//!   Nothing is changed until "Save" is pressed.
class TFP_ArsenalMenu : ChimeraMenuBase
{
	protected static const ResourceName BUTTON_LAYOUT = "{D27D044A8145DC7C}UI/layouts/WidgetLibrary/Buttons/WLib_ButtonTextUnderlined.layout";
	protected static const ResourceName EDIT_BOX_LAYOUT = "{0022F0B45ADBC5AC}UI/layouts/WidgetLibrary/EditBox/WLib_EditBox.layout";
	protected static const ResourceName LABEL_FONT = "{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt";
	protected static const ResourceName ITEM_PREVIEW_MANAGER_PREFAB = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";

	//! Must match the Panel size in TFP_ArsenalMenu.layout (panel is centered on screen)
	protected static const float PANEL_WIDTH = 1640;
	protected static const float PANEL_HEIGHT = 900;
	protected static const float CLOSE_BUTTON_SIZE = 40;
	protected static const float MARGIN = 24;
	protected static const float CATEGORY_WIDTH = 300;
	protected static const float ITEM_LIST_WIDTH = 640;
	protected static const float HEADER_HEIGHT = 96;
	protected static const float FOOTER_HEIGHT = 110;
	protected static const float SEARCH_HEIGHT = 56;

	//! More rows make the menu slow (every row is a widget library button)
	protected static const int MAX_ROWS = 150;

	protected static const float REFRESH_INTERVAL = 0.5;

	protected static SCR_ArsenalComponent s_PendingArsenal;
	protected static bool s_bPendingEditor;

	protected SCR_ArsenalComponent m_Arsenal;
	protected bool m_bEditor;
	protected TFP_ArsenalCatalog m_Catalog;
	protected SCR_ChimeraCharacter m_Character;

	protected TFP_EArsenalCategory m_eCategory = TFP_EArsenalCategory.PRIMARY;
	protected string m_sSearch;
	protected bool m_bCompatibleMagazinesOnly = true;

	// Editor state (local copy until saved)
	protected TFP_EArsenalMode m_eEditMode;
	protected ref array<int> m_aEditMask = {};
	protected int m_iFactionPresetIndex = -1;

	// Widgets
	protected TextWidget m_wTitle;
	protected TextWidget m_wInfo;
	protected TextWidget m_wFeedback;
	protected Widget m_wCategoryScroll;
	protected Widget m_wCategoryList;
	protected Widget m_wSearchHolder;
	protected Widget m_wItemScroll;
	protected Widget m_wItemList;
	protected Widget m_wToolbar;
	protected ItemPreviewWidget m_wPlayerRender;
	protected SCR_EditBoxComponent m_SearchBox;

	// Preview
	protected ItemPreviewManagerEntity m_PreviewManager;
	protected PreviewRenderAttributes m_PreviewAttributes;
	protected ref SCR_InventoryCharacterWidgetHelper m_CharacterHelper;

	protected ref TFP_ArsenalMenuCloseHandler m_CloseHandler;
	protected ref map<SCR_ButtonBaseComponent, int> m_mItemButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mRemoveButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mCategoryButtons = new map<SCR_ButtonBaseComponent, int>();
	protected SCR_ButtonTextComponent m_ModeButton;
	protected SCR_ButtonTextComponent m_FactionButton;
	protected SCR_ButtonTextComponent m_CompatibleButton;

	protected float m_fRefreshTimer;
	protected string m_sInventorySignature;
	protected ref map<ResourceName, int> m_mCarriedCounts = new map<ResourceName, int>();
	protected ref array<typename> m_aCarriedWells = {};
	protected ref array<Faction> m_aFactions = {};

	//------------------------------------------------------------------------------------------------
	//! Open the arsenal for the local player (player mode)
	static void OpenForPlayer(SCR_ArsenalComponent arsenal)
	{
		if (!arsenal)
			return;

		s_PendingArsenal = arsenal;
		s_bPendingEditor = false;
		GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.TFP_ArsenalMenu);
	}

	//------------------------------------------------------------------------------------------------
	//! Open the whitelist editor (Game Master)
	static void OpenForEditor(SCR_ArsenalComponent arsenal)
	{
		if (!arsenal)
			return;

		s_PendingArsenal = arsenal;
		s_bPendingEditor = true;
		GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.TFP_ArsenalMenu);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		m_Arsenal = s_PendingArsenal;
		m_bEditor = s_bPendingEditor;
		s_PendingArsenal = null;

		m_Catalog = TFP_ArsenalCatalog.GetInstance();
		m_Character = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());

		Widget root = GetRootWidget();
		m_wTitle = TextWidget.Cast(root.FindAnyWidget("Title"));
		m_wInfo = TextWidget.Cast(root.FindAnyWidget("Info"));
		m_wFeedback = TextWidget.Cast(root.FindAnyWidget("Feedback"));
		m_wCategoryScroll = root.FindAnyWidget("CategoryScroll");
		m_wCategoryList = root.FindAnyWidget("CategoryList");
		m_wSearchHolder = root.FindAnyWidget("SearchHolder");
		m_wItemScroll = root.FindAnyWidget("ItemScroll");
		m_wItemList = root.FindAnyWidget("ItemList");
		m_wToolbar = root.FindAnyWidget("Toolbar");
		m_wPlayerRender = ItemPreviewWidget.Cast(root.FindAnyWidget("playerRender"));

		if (!m_Arsenal || !m_Catalog || !m_wCategoryList || !m_wItemList || !m_wToolbar)
		{
			Print("[TFP_ArsenalMenu] Menu could not be initialized (arsenal/catalog/layout missing)", LogLevel.ERROR);
			Close();
			return;
		}

		if (!m_bEditor && !m_Character)
		{
			Close();
			return;
		}

		ArrangeWidgets();
		CreateCloseButton(root);
		CreateSearchBox();

		GetGame().GetInputManager().AddActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		SCR_PlayerController.TFP_GetOnArsenalFeedback().Insert(OnFeedback);
		m_Arsenal.TFP_GetOnConfigChanged().Insert(OnArsenalConfigChanged);

		if (m_bEditor)
		{
			m_eEditMode = m_Arsenal.TFP_GetMode();
			m_Arsenal.TFP_GetWhitelist(m_aEditMask);
			// Opening the editor on a vanilla arsenal: suggest the whitelist mode
			if (m_eEditMode == TFP_EArsenalMode.VANILLA)
				m_eEditMode = TFP_EArsenalMode.WHITELIST;

			FactionManager factionManager = GetGame().GetFactionManager();
			if (factionManager)
				factionManager.GetFactionsList(m_aFactions);

			if (m_wTitle)
				m_wTitle.SetText("Arsenal editor");

			if (m_wPlayerRender)
				m_wPlayerRender.SetVisible(false);

			SetFeedback("Click items to allow/forbid them. Nothing changes until you press Save.", true);
		}
		else
		{
			if (m_wTitle)
				m_wTitle.SetText("Arsenal");

			InitPreview();
			SetFeedback("Click an item to equip it. Drag the character to rotate.", true);
		}

		if (!m_Arsenal.TFP_IsCatalogInSync())
			SetFeedback("Warning: your mods differ from the server, items may not match", false);

		BuildToolbar();
		SelectFirstCategory();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();

		GetGame().GetInputManager().RemoveActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		SCR_PlayerController.TFP_GetOnArsenalFeedback().Remove(OnFeedback);

		if (m_Arsenal)
			m_Arsenal.TFP_GetOnConfigChanged().Remove(OnArsenalConfigChanged);

		if (m_CharacterHelper)
			GetGame().GetWorkspace().RemoveHandler(m_CharacterHelper);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);

		// Rotation/zoom of the character preview uses the inventory input actions
		if (m_CharacterHelper && m_PreviewAttributes && m_PreviewManager)
		{
			GetGame().GetInputManager().ActivateContext("InventoryMenuContext");
			if (m_CharacterHelper.Update(tDelta, m_PreviewAttributes))
				m_PreviewManager.SetPreviewItem(m_wPlayerRender, m_Character, m_PreviewAttributes);
		}

		m_fRefreshTimer += tDelta;
		if (m_fRefreshTimer < REFRESH_INTERVAL)
			return;

		m_fRefreshTimer = 0;

		if (!m_Arsenal)
		{
			Close();
			return;
		}

		if (m_bEditor)
			return;

		string reason;
		if (!CanUseArsenal(reason))
		{
			SCR_HintManagerComponent.ShowCustomHint(reason, "Arsenal", 3);
			Close();
			return;
		}

		// Rebuild only if the inventory changed (keeps hover and scroll position stable)
		if (UpdateCarriedItems())
		{
			RefreshAll();
			RefreshPreview();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanUseArsenal(out string reason)
	{
		if (!m_Arsenal.TFP_IsEnabled())
		{
			reason = "The arsenal was closed by the Game Master";
			return false;
		}

		if (!m_Character || m_Character.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
		{
			reason = "You cannot use the arsenal right now";
			return false;
		}

		if (vector.Distance(m_Character.GetOrigin(), m_Arsenal.GetOwner().GetOrigin()) > TFP_ArsenalServer.MAX_DISTANCE)
		{
			reason = "Too far away from the arsenal";
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBack()
	{
		// ESC first leaves the search box, a second ESC closes the menu
		if (m_SearchBox && m_SearchBox.IsInWriteMode())
			return;

		Close();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnArsenalConfigChanged()
	{
		if (m_bEditor)
			return;

		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFeedback(string message, bool success)
	{
		SetFeedback(message, success);
	}

	//===================================== LAYOUT =====================================

	//------------------------------------------------------------------------------------------------
	//! Position all columns inside the panel (top left anchored, absolute pixels)
	protected void ArrangeWidgets()
	{
		float contentHeight = PANEL_HEIGHT - HEADER_HEIGHT - FOOTER_HEIGHT;
		float itemLeft = MARGIN + CATEGORY_WIDTH + MARGIN;
		float previewLeft = itemLeft + ITEM_LIST_WIDTH + MARGIN;

		Place(m_wTitle, MARGIN, 14, 900, 44);
		Place(m_wInfo, MARGIN, 58, PANEL_WIDTH - 2 * MARGIN - CLOSE_BUTTON_SIZE, 30);
		Place(m_wCategoryScroll, MARGIN, HEADER_HEIGHT, CATEGORY_WIDTH, contentHeight);
		Place(m_wSearchHolder, itemLeft, HEADER_HEIGHT, ITEM_LIST_WIDTH, SEARCH_HEIGHT);
		Place(m_wItemScroll, itemLeft, HEADER_HEIGHT + SEARCH_HEIGHT + 8, ITEM_LIST_WIDTH, contentHeight - SEARCH_HEIGHT - 8);
		Place(m_wPlayerRender, previewLeft, HEADER_HEIGHT, PANEL_WIDTH - previewLeft - MARGIN, contentHeight);
		Place(m_wToolbar, MARGIN, PANEL_HEIGHT - FOOTER_HEIGHT + 12, PANEL_WIDTH - 2 * MARGIN, 48);
		Place(m_wFeedback, MARGIN, PANEL_HEIGHT - 44, PANEL_WIDTH - 2 * MARGIN, 30);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Place(Widget w, float x, float y, float width, float height)
	{
		if (!w)
			return;

		FrameSlot.SetAnchorMin(w, 0, 0);
		FrameSlot.SetAnchorMax(w, 0, 0);
		FrameSlot.SetAlignment(w, 0, 0);
		FrameSlot.SetPos(w, x, y);
		FrameSlot.SetSize(w, width, height);
	}

	//------------------------------------------------------------------------------------------------
	protected void CreateSearchBox()
	{
		if (!m_wSearchHolder)
			return;

		Widget w = GetGame().GetWorkspace().CreateWidgets(EDIT_BOX_LAYOUT, m_wSearchHolder);
		if (!w)
			return;

		FrameSlot.SetAnchorMin(w, 0, 0);
		FrameSlot.SetAnchorMax(w, 1, 1);
		FrameSlot.SetOffsets(w, 0, 0, 0, 0);

		m_SearchBox = SCR_EditBoxComponent.Cast(w.FindHandler(SCR_EditBoxComponent));
		if (!m_SearchBox)
			return;

		m_SearchBox.SetLabel("Search");
		m_SearchBox.m_OnChanged.Insert(OnSearchChanged);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSearchChanged(SCR_EditBoxComponent comp, string value)
	{
		value.ToLower();
		value.TrimInPlace();
		if (value == m_sSearch)
			return;

		m_sSearch = value;
		RefreshItems();
	}

	//===================================== PREVIEW =====================================

	//------------------------------------------------------------------------------------------------
	protected void InitPreview()
	{
		if (!m_wPlayerRender || !m_Character)
			return;

		ChimeraWorld world = ChimeraWorld.CastFrom(m_Character.GetWorld());
		if (!world)
			return;

		m_PreviewManager = world.GetItemPreviewManager();
		if (!m_PreviewManager)
		{
			// Same as the vanilla inventory: spawn the local preview manager on demand
			Resource resource = Resource.Load(ITEM_PREVIEW_MANAGER_PREFAB);
			if (resource.IsValid())
				GetGame().SpawnEntityPrefabLocal(resource, world);

			m_PreviewManager = world.GetItemPreviewManager();
		}

		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(m_Character.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (storage)
		{
			ItemAttributeCollection collection = storage.GetAttributes();
			if (collection)
				m_PreviewAttributes = PreviewRenderAttributes.Cast(collection.FindAttribute(SCR_CharacterInventoryPreviewAttributes));
		}

		m_CharacterHelper = new SCR_InventoryCharacterWidgetHelper(m_wPlayerRender, GetGame().GetWorkspace());
		RefreshPreview();
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshPreview()
	{
		if (m_PreviewManager && m_wPlayerRender && m_Character)
			m_PreviewManager.SetPreviewItem(m_wPlayerRender, m_Character, m_PreviewAttributes, true);
	}

	//===================================== DATA =====================================

	//------------------------------------------------------------------------------------------------
	//! Count carried items by prefab. \return true if anything changed since the last call
	protected bool UpdateCarriedItems()
	{
		m_mCarriedCounts.Clear();
		if (!m_Character)
			return false;

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(m_Character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!manager)
			return false;

		array<IEntity> items = {};
		manager.GetItems(items, EStoragePurpose.PURPOSE_ANY);

		string signature;
		foreach (IEntity item : items)
		{
			if (!item || !item.GetPrefabData())
				continue;

			ResourceName prefab = item.GetPrefabData().GetPrefabName();
			int count = m_mCarriedCounts.Get(prefab);
			m_mCarriedCounts.Set(prefab, count + 1);
			signature += prefab;
		}

		TFP_ArsenalCompatibility.GetCarriedMagazineWells(m_Character, m_aCarriedWells);

		if (signature == m_sInventorySignature)
			return false;

		m_sInventorySignature = signature;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAllowed(int index)
	{
		if (m_bEditor)
		{
			if (m_eEditMode == TFP_EArsenalMode.FULL)
				return true;

			return TFP_ArsenalMask.IsSet(m_aEditMask, index);
		}

		return m_Arsenal.TFP_IsItemAllowed(index);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the item is listed in the current view
	protected bool IsVisible(TFP_ArsenalCatalogEntry entry, bool ignoreCategory = false)
	{
		// Players only see allowed items, the Game Master sees everything
		if (!m_bEditor && !IsAllowed(entry.m_iIndex))
			return false;

		if (!m_sSearch.IsEmpty())
		{
			string name = entry.GetDisplayName();
			name.ToLower();
			string prefab = entry.m_sPrefab;
			prefab.ToLower();
			return name.Contains(m_sSearch) || prefab.Contains(m_sSearch);
		}

		if (!ignoreCategory && entry.m_eCategory != m_eCategory)
			return false;

		if (!m_bEditor && m_bCompatibleMagazinesOnly && entry.m_eCategory == TFP_EArsenalCategory.AMMO && !m_aCarriedWells.IsEmpty())
			return TFP_ArsenalCompatibility.IsMagazineCompatible(entry.m_sPrefab, m_aCarriedWells);

		return true;
	}

	//===================================== BUILD UI =====================================

	//------------------------------------------------------------------------------------------------
	protected void RefreshAll()
	{
		UpdateCarriedItems();
		RefreshInfo();
		RefreshCategories();
		RefreshItems();
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshInfo()
	{
		if (!m_wInfo)
			return;

		int total = m_Catalog.Count();
		string text;
		if (m_bEditor)
		{
			int allowed = total;
			if (m_eEditMode == TFP_EArsenalMode.WHITELIST)
				allowed = TFP_ArsenalMask.CountSet(m_aEditMask, total);

			text = string.Format("Mode: %1   |   %2 of %3 items allowed", GetModeLabel(m_eEditMode), allowed, total);
			if (m_eEditMode == TFP_EArsenalMode.VANILLA)
				text = "Mode: Vanilla   |   TFP arsenal disabled, the box behaves like a normal vanilla arsenal";
		}
		else
		{
			if (m_Arsenal.TFP_GetMode() == TFP_EArsenalMode.FULL)
				text = "Full arsenal";
			else
				text = "Limited arsenal (selected by the Game Master)";
		}

		m_wInfo.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	protected void SelectFirstCategory()
	{
		foreach (TFP_EArsenalCategory category : TFP_ArsenalCategoryHelper.ORDER)
		{
			if (CountInCategory(category, false) > 0)
			{
				m_eCategory = category;
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] allowedOnly count only allowed items (editor) / always only allowed for players
	protected int CountInCategory(TFP_EArsenalCategory category, bool allowedOnly)
	{
		int count;
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			TFP_ArsenalCatalogEntry entry = m_Catalog.Get(i);
			if (entry.m_eCategory != category)
				continue;

			if ((allowedOnly || !m_bEditor) && !IsAllowed(i))
				continue;

			count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshCategories()
	{
		ClearChildren(m_wCategoryList);
		m_mCategoryButtons.Clear();

		foreach (TFP_EArsenalCategory category : TFP_ArsenalCategoryHelper.ORDER)
		{
			int total = CountInCategory(category, false);
			if (total == 0)
				continue;

			string label = TFP_ArsenalCategoryHelper.GetLabel(category);
			if (m_bEditor)
				label += string.Format("  (%1/%2)", CountInCategory(category, true), total);
			else
				label += string.Format("  (%1)", total);

			if (category == m_eCategory && m_sSearch.IsEmpty())
				label = "> " + label;

			SCR_ButtonBaseComponent button = CreateButton(m_wCategoryList, label);
			if (!button)
				continue;

			button.m_OnClicked.Insert(OnCategoryClicked);
			m_mCategoryButtons.Insert(button, category);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCategoryClicked(SCR_ButtonBaseComponent button)
	{
		int category;
		if (!m_mCategoryButtons.Find(button, category))
			return;

		m_eCategory = category;

		// Selecting a category clears the search
		if (m_SearchBox && !m_sSearch.IsEmpty())
		{
			m_sSearch = string.Empty;
			m_SearchBox.SetValue(string.Empty);
		}

		RefreshCategories();
		RefreshItems();
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshItems()
	{
		ClearChildren(m_wItemList);
		m_mItemButtons.Clear();
		m_mRemoveButtons.Clear();

		if (!m_sSearch.IsEmpty())
			CreateLabel(m_wItemList, string.Format("Search: \"%1\" (all categories)", m_sSearch));
		else
			CreateLabel(m_wItemList, TFP_ArsenalCategoryHelper.GetLabel(m_eCategory));

		int shown;
		int hidden;
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			TFP_ArsenalCatalogEntry entry = m_Catalog.Get(i);
			if (!IsVisible(entry))
				continue;

			if (shown >= MAX_ROWS)
			{
				hidden++;
				continue;
			}

			CreateItemRow(entry);
			shown++;
		}

		if (shown == 0)
			CreateLabel(m_wItemList, "No items");

		if (hidden > 0)
			CreateLabel(m_wItemList, string.Format("... %1 more, use the search to narrow down", hidden));
	}

	//------------------------------------------------------------------------------------------------
	protected void CreateItemRow(TFP_ArsenalCatalogEntry entry)
	{
		string name = entry.GetDisplayName();
		if (!m_sSearch.IsEmpty())
			name += "   [" + TFP_ArsenalCategoryHelper.GetLabel(entry.m_eCategory) + "]";

		if (m_bEditor)
		{
			string check = "[  ]  ";
			if (IsAllowed(entry.m_iIndex))
				check = "[X]  ";

			SCR_ButtonBaseComponent toggle = CreateButton(m_wItemList, check + name);
			if (toggle)
			{
				toggle.m_OnClicked.Insert(OnItemClicked);
				m_mItemButtons.Insert(toggle, entry.m_iIndex);
			}

			return;
		}

		int carried = m_mCarriedCounts.Get(entry.m_sPrefab);
		bool equipCategory = TFP_ArsenalCategoryHelper.IsEquipCategory(entry.m_eCategory);

		string label = name;
		if (carried > 0)
		{
			if (equipCategory)
				label = "> " + name + "   (equipped)";
			else
				label = name + string.Format("   x%1", carried);
		}

		// Row: [item button (fill)] [-]
		Widget row = GetGame().GetWorkspace().CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, m_wItemList);
		if (!row)
			return;

		LayoutSlot.SetHorizontalAlign(row, LayoutHorizontalAlign.Stretch);

		SCR_ButtonBaseComponent button = CreateButton(row, label);
		if (button)
		{
			LayoutSlot.SetSizeMode(button.GetRootWidget(), LayoutSizeMode.Fill);
			button.m_OnClicked.Insert(OnItemClicked);
			m_mItemButtons.Insert(button, entry.m_iIndex);
		}

		// Clothing with storage is not removable here (its content would be lost), use the inventory instead
		if (carried > 0 && CanRemove(entry.m_eCategory))
		{
			SCR_ButtonBaseComponent removeButton = CreateButton(row, "  -  ");
			if (removeButton)
			{
				removeButton.m_OnClicked.Insert(OnRemoveClicked);
				m_mRemoveButtons.Insert(removeButton, entry.m_iIndex);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CanRemove(TFP_EArsenalCategory category)
	{
		switch (category)
		{
			case TFP_EArsenalCategory.UNIFORM:
			case TFP_EArsenalCategory.PANTS:
			case TFP_EArsenalCategory.VEST:
			case TFP_EArsenalCategory.BACKPACK:
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnItemClicked(SCR_ButtonBaseComponent button)
	{
		int index;
		if (!m_mItemButtons.Find(button, index))
			return;

		if (m_bEditor)
		{
			ToggleEditItem(index);
			return;
		}

		TFP_ArsenalCatalogEntry entry = m_Catalog.Get(index);
		if (!entry)
			return;

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (!playerController)
			return;

		TFP_EArsenalRequest request = TFP_EArsenalRequest.ADD;
		if (TFP_ArsenalCategoryHelper.IsEquipCategory(entry.m_eCategory))
			request = TFP_EArsenalRequest.EQUIP;

		playerController.TFP_Arsenal_RequestItem(m_Arsenal, index, request);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRemoveClicked(SCR_ButtonBaseComponent button)
	{
		int index;
		if (!m_mRemoveButtons.Find(button, index))
			return;

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestItem(m_Arsenal, index, TFP_EArsenalRequest.REMOVE);
	}

	//===================================== EDITOR =====================================

	//------------------------------------------------------------------------------------------------
	protected void ToggleEditItem(int index)
	{
		// Editing single items in FULL mode switches to a whitelist that starts with everything
		if (m_eEditMode != TFP_EArsenalMode.WHITELIST)
		{
			SetAllInMask(true);
			m_eEditMode = TFP_EArsenalMode.WHITELIST;
			UpdateModeButton();
		}

		TFP_ArsenalMask.Set(m_aEditMask, index, !TFP_ArsenalMask.IsSet(m_aEditMask, index));
		RefreshInfo();
		RefreshCategories();
		RefreshItems();
	}

	//------------------------------------------------------------------------------------------------
	protected void SetAllInMask(bool value)
	{
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			TFP_ArsenalMask.Set(m_aEditMask, i, value);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Set every item of the current view (category or search result)
	protected void SetVisibleInMask(bool value)
	{
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			if (IsVisible(m_Catalog.Get(i)))
				TFP_ArsenalMask.Set(m_aEditMask, i, value);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildToolbar()
	{
		ClearChildren(m_wToolbar);

		if (!m_bEditor)
		{
			m_CompatibleButton = CreateTextButton(m_wToolbar, "");
			if (m_CompatibleButton)
				m_CompatibleButton.m_OnClicked.Insert(OnCompatibleClicked);

			UpdateCompatibleButton();
			return;
		}

		m_ModeButton = CreateTextButton(m_wToolbar, "");
		if (m_ModeButton)
			m_ModeButton.m_OnClicked.Insert(OnModeClicked);

		UpdateModeButton();

		SCR_ButtonTextComponent button = CreateTextButton(m_wToolbar, "Allow shown");
		if (button)
			button.m_OnClicked.Insert(OnAllowShownClicked);

		button = CreateTextButton(m_wToolbar, "Forbid shown");
		if (button)
			button.m_OnClicked.Insert(OnForbidShownClicked);

		button = CreateTextButton(m_wToolbar, "Clear all");
		if (button)
			button.m_OnClicked.Insert(OnClearAllClicked);

		m_FactionButton = CreateTextButton(m_wToolbar, "");
		if (m_FactionButton)
			m_FactionButton.m_OnClicked.Insert(OnFactionClicked);

		UpdateFactionButton();

		button = CreateTextButton(m_wToolbar, "Add faction items");
		if (button)
			button.m_OnClicked.Insert(OnAddFactionClicked);

		button = CreateTextButton(m_wToolbar, "SAVE");
		if (button)
			button.m_OnClicked.Insert(OnSaveClicked);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnModeClicked(SCR_ButtonBaseComponent button)
	{
		switch (m_eEditMode)
		{
			case TFP_EArsenalMode.VANILLA:
				m_eEditMode = TFP_EArsenalMode.FULL;
				break;

			case TFP_EArsenalMode.FULL:
				m_eEditMode = TFP_EArsenalMode.WHITELIST;
				break;

			default:
				m_eEditMode = TFP_EArsenalMode.VANILLA;
				break;
		}

		UpdateModeButton();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateModeButton()
	{
		if (m_ModeButton)
			m_ModeButton.SetText("Mode: " + GetModeLabel(m_eEditMode));
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetModeLabel(TFP_EArsenalMode mode)
	{
		switch (mode)
		{
			case TFP_EArsenalMode.FULL: return "Full";
			case TFP_EArsenalMode.WHITELIST: return "Whitelist";
		}

		return "Vanilla";
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAllowShownClicked(SCR_ButtonBaseComponent button)
	{
		if (m_eEditMode != TFP_EArsenalMode.WHITELIST)
		{
			m_eEditMode = TFP_EArsenalMode.WHITELIST;
			UpdateModeButton();
		}

		SetVisibleInMask(true);
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnForbidShownClicked(SCR_ButtonBaseComponent button)
	{
		if (m_eEditMode != TFP_EArsenalMode.WHITELIST)
		{
			SetAllInMask(m_eEditMode == TFP_EArsenalMode.FULL);
			m_eEditMode = TFP_EArsenalMode.WHITELIST;
			UpdateModeButton();
		}

		SetVisibleInMask(false);
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnClearAllClicked(SCR_ButtonBaseComponent button)
	{
		m_aEditMask.Clear();
		m_eEditMode = TFP_EArsenalMode.WHITELIST;
		UpdateModeButton();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFactionClicked(SCR_ButtonBaseComponent button)
	{
		if (m_aFactions.IsEmpty())
			return;

		m_iFactionPresetIndex++;
		if (m_iFactionPresetIndex >= m_aFactions.Count())
			m_iFactionPresetIndex = 0;

		UpdateFactionButton();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFactionButton()
	{
		if (!m_FactionButton)
			return;

		Faction faction = GetPresetFaction();
		if (faction)
			m_FactionButton.SetText("Faction: " + faction.GetFactionKey());
		else
			m_FactionButton.SetText("Faction: (pick)");
	}

	//------------------------------------------------------------------------------------------------
	protected Faction GetPresetFaction()
	{
		if (!m_aFactions.IsIndexValid(m_iFactionPresetIndex))
			return null;

		return m_aFactions[m_iFactionPresetIndex];
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAddFactionClicked(SCR_ButtonBaseComponent button)
	{
		Faction faction = GetPresetFaction();
		if (!faction)
		{
			SetFeedback("Pick a faction first (click the Faction button)", false);
			return;
		}

		if (m_eEditMode != TFP_EArsenalMode.WHITELIST)
		{
			SetAllInMask(m_eEditMode == TFP_EArsenalMode.FULL);
			m_eEditMode = TFP_EArsenalMode.WHITELIST;
			UpdateModeButton();
		}

		FactionKey key = faction.GetFactionKey();
		int added;
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			if (!m_Catalog.Get(i).BelongsToFaction(key))
				continue;

			if (!TFP_ArsenalMask.IsSet(m_aEditMask, i))
				added++;

			TFP_ArsenalMask.Set(m_aEditMask, i, true);
		}

		SetFeedback(string.Format("Added %1 items of faction %2", added, key), true);
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSaveClicked(SCR_ButtonBaseComponent button)
	{
		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (!playerController)
			return;

		array<int> mask = {};
		if (m_eEditMode == TFP_EArsenalMode.WHITELIST)
		{
			mask.Copy(m_aEditMask);
			// Make sure the mask covers the whole catalog
			TFP_ArsenalMask.Set(mask, m_Catalog.Count() - 1, TFP_ArsenalMask.IsSet(mask, m_Catalog.Count() - 1));
		}

		playerController.TFP_Arsenal_RequestConfig(m_Arsenal, m_eEditMode, mask);
		SetFeedback("Saving...", true);
	}

	//===================================== PLAYER TOOLBAR =====================================

	//------------------------------------------------------------------------------------------------
	protected void OnCompatibleClicked(SCR_ButtonBaseComponent button)
	{
		m_bCompatibleMagazinesOnly = !m_bCompatibleMagazinesOnly;
		UpdateCompatibleButton();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateCompatibleButton()
	{
		if (!m_CompatibleButton)
			return;

		if (m_bCompatibleMagazinesOnly)
			m_CompatibleButton.SetText("Magazines: only for my weapons");
		else
			m_CompatibleButton.SetText("Magazines: all");
	}

	//===================================== HELPERS =====================================

	//------------------------------------------------------------------------------------------------
	protected void SetFeedback(string message, bool success)
	{
		if (!m_wFeedback)
			return;

		m_wFeedback.SetText(message);
		if (success)
			m_wFeedback.SetColor(Color.FromRGBA(200, 230, 200, 255));
		else
			m_wFeedback.SetColor(Color.FromRGBA(255, 120, 100, 255));
	}

	//------------------------------------------------------------------------------------------------
	//! X button in the top right corner of the (centered) panel
	protected void CreateCloseButton(Widget root)
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();

		Widget container = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 100, root);
		FrameSlot.SetAnchorMin(container, 0.5, 0.5);
		FrameSlot.SetAnchorMax(container, 0.5, 0.5);
		FrameSlot.SetPos(container, PANEL_WIDTH * 0.5 - CLOSE_BUTTON_SIZE - 10, -PANEL_HEIGHT * 0.5 + 10);
		FrameSlot.SetSize(container, CLOSE_BUTTON_SIZE, CLOSE_BUTTON_SIZE);

		Widget background = workspace.CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.IGNORE_CURSOR, Color.FromRGBA(160, 40, 30, 255), 1, container);
		FrameSlot.SetAnchorMin(background, 0, 0);
		FrameSlot.SetAnchorMax(background, 1, 1);
		FrameSlot.SetOffsets(background, 0, 0, 0, 0);

		TextWidget text = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, Color.FromRGBA(255, 255, 255, 255), 2, container));
		if (text)
		{
			FrameSlot.SetAnchorMin(text, 0.5, 0.5);
			FrameSlot.SetAnchorMax(text, 0.5, 0.5);
			FrameSlot.SetAlignment(text, 0.5, 0.5);
			FrameSlot.SetPos(text, 0, 0);
			FrameSlot.SetSize(text, 20, 30);
			text.SetFont(LABEL_FONT);
			text.SetExactFontSize(26);
			text.SetText("X");
		}

		Widget button = workspace.CreateWidget(WidgetType.ButtonWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(255, 255, 255, 0), 10, container);
		FrameSlot.SetAnchorMin(button, 0, 0);
		FrameSlot.SetAnchorMax(button, 1, 1);
		FrameSlot.SetOffsets(button, 0, 0, 0, 0);

		m_CloseHandler = new TFP_ArsenalMenuCloseHandler();
		m_CloseHandler.m_Menu = this;
		button.AddHandler(m_CloseHandler);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ButtonBaseComponent CreateButton(Widget parent, string text)
	{
		SCR_ButtonTextComponent textButton = CreateTextButton(parent, text);
		if (!textButton)
			return null;

		return textButton;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ButtonTextComponent CreateTextButton(Widget parent, string text)
	{
		Widget w = GetGame().GetWorkspace().CreateWidgets(BUTTON_LAYOUT, parent);
		if (!w)
			return null;

		LayoutSlot.SetPadding(w, 0, 2, 8, 2);
		LayoutSlot.SetHorizontalAlign(w, LayoutHorizontalAlign.Stretch);

		SCR_ButtonTextComponent textButton = SCR_ButtonTextComponent.Cast(w.FindHandler(SCR_ButtonTextComponent));
		if (textButton)
			textButton.SetText(text);

		return textButton;
	}

	//------------------------------------------------------------------------------------------------
	protected void CreateLabel(Widget parent, string text)
	{
		TextWidget label = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(220, 220, 220, 255), 0, parent));
		if (!label)
			return;

		label.SetFont(LABEL_FONT);
		label.SetExactFontSize(20);
		label.SetText(text);
		LayoutSlot.SetPadding(label, 0, 4, 0, 8);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearChildren(Widget parent)
	{
		if (!parent)
			return;

		Widget child = parent.GetChildren();
		while (child)
		{
			Widget next = child.GetSibling();
			child.RemoveFromHierarchy();
			child = next;
		}
	}
}
