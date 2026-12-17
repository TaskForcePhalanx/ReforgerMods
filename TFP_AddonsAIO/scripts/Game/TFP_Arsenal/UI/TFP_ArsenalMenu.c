//------------------------------------------------------------------------------------------------
//! Order of the left item list
enum TFP_EArsenalSort
{
	NAME_ASC,
	NAME_DESC,
	CAPACITY_DESC,
	CAPACITY_ASC,
	ARMOR_DESC,
	ARMOR_ASC
}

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
//! ACE3 style arsenal for players ("Open Arsenal" on an arsenal box that the Game Master switched to TFP mode).
//!
//!   left:   slots (weapons, clothing). The selected slot decides what the other columns show.
//!   middle: items for the selected slot, one click equips (replaces the worn item).
//!   center: 3D preview of the own character (drag to rotate, wheel to zoom).
//!   right:  for uniform/vest/backpack: everything inside it (tabs by item type, click = +1, "-" = -1).
//!           for weapons: every attachment slot with the attachments that fit.
//!   bottom: loadouts (save, load, share with the server, export / import through the clipboard).
//!
//! The Game Master edits the whitelist in TFP_ArsenalEditorMenu.
class TFP_ArsenalMenu : ChimeraMenuBase
{
	protected static const ResourceName BUTTON_LAYOUT = "{D27D044A8145DC7C}UI/layouts/WidgetLibrary/Buttons/WLib_ButtonTextUnderlined.layout";
	protected static const ResourceName EDIT_BOX_LAYOUT = "{0022F0B45ADBC5AC}UI/layouts/WidgetLibrary/EditBox/WLib_EditBox.layout";
	protected static const ResourceName LABEL_FONT = "{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt";
	protected static const ResourceName ITEM_PREVIEW_MANAGER_PREFAB = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";

	//! Must match the Panel size in TFP_ArsenalMenu.layout (panel is centered on screen)
	protected static const float PANEL_WIDTH = 1760;
	protected static const float PANEL_HEIGHT = 900;
	protected static const float CLOSE_BUTTON_SIZE = 40;
	protected static const float MARGIN = 24;
	protected static const float SLOT_WIDTH = 240;
	protected static const float ITEM_WIDTH = 470;
	protected static const float RIGHT_WIDTH = 470;
	protected static const float TABS_WIDTH = 150;
	protected static const float HEADER_HEIGHT = 64;
	protected static const float FOOTER_HEIGHT = 136;
	protected static const float SEARCH_HEIGHT = 48;
	protected static const float SORT_WIDTH = 120;
	protected static const float STATS_HEIGHT = 150;
	protected static const float ICON_SIZE = 56;
	protected static const float SLOT_ICON_SIZE = 52;

	//! More rows make the menu slow (every row is a widget library button plus an item preview render)
	protected static const int MAX_ROWS = 100;
	protected static const float REFRESH_INTERVAL = 0.5;

	protected static SCR_ArsenalComponent s_PendingArsenal;

	protected SCR_ArsenalComponent m_Arsenal;
	protected TFP_ArsenalCatalog m_Catalog;
	protected SCR_ChimeraCharacter m_Character;
	protected SCR_InventoryStorageManagerComponent m_Manager;

	protected TFP_EArsenalCategory m_eSlot = TFP_EArsenalCategory.PRIMARY;
	protected TFP_EArsenalCategory m_eRightTab = TFP_EArsenalCategory.AMMO;
	protected string m_sSearch;
	protected bool m_bCompatibleMagazinesOnly = true;
	protected bool m_bLoadoutView;
	protected bool m_bHidden;
	protected TFP_EArsenalSort m_eLeftSort = TFP_EArsenalSort.NAME_ASC;
	protected ref map<ResourceName, float> m_mCapacityCache = new map<ResourceName, float>();
	protected ref map<ResourceName, float> m_mArmorCache = new map<ResourceName, float>();		//!< armor attribute level (flat damage reduction)
	protected ref map<ResourceName, float> m_mArmorPctCache = new map<ResourceName, float>();	//!< best kinetic protection of the item's armor hit zones in %
	protected bool m_bRightDescending;
	protected string m_sRightSearch;
	protected int m_iSelectedItem = -1;	//!< catalog index shown in the info line / stats

	// Widgets
	protected TextWidget m_wTitle;
	protected TextWidget m_wInfo;
	protected TextWidget m_wFeedback;
	protected Widget m_wSlotList;
	protected Widget m_wSearchHolder;
	protected Widget m_wItemList;
	protected Widget m_wRightTabs;
	protected Widget m_wRightList;
	protected Widget m_wToolbar;
	protected ItemPreviewWidget m_wPlayerRender;
	protected SCR_EditBoxComponent m_SearchBox;
	protected SCR_EditBoxComponent m_RightSearchBox;
	protected SCR_ButtonTextComponent m_MagazineFilterButton;
	protected SCR_ButtonTextComponent m_LeftSortButton;
	protected SCR_ButtonTextComponent m_RightSortButton;
	protected Widget m_wRightSearchHolder;
	protected Widget m_wSortHolderLeft;
	protected Widget m_wSortHolderRight;
	protected Widget m_wStatsPanel;
	protected ref array<TextWidget> m_aStatLines = {};
	protected TextWidget m_wWeightText;
	protected TextWidget m_wItemInfoText;
	protected SCR_CharacterInventoryStorageComponent m_CharStorage;

	// Preview
	protected ItemPreviewManagerEntity m_PreviewManager;
	protected PreviewRenderAttributes m_PreviewAttributes;
	protected ref SCR_InventoryCharacterWidgetHelper m_CharacterHelper;
	protected ref TFP_ArsenalMenuCloseHandler m_CloseHandler;

	// Button -> data
	protected ref map<SCR_ButtonBaseComponent, int> m_mSlotButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mItemButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mTabButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mAddButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mRemoveButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mAttachButtons = new map<SCR_ButtonBaseComponent, int>();	//!< key -> catalog index, slot in m_mAttachSlots
	protected ref map<SCR_ButtonBaseComponent, int> m_mAttachSlots = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mDetachButtons = new map<SCR_ButtonBaseComponent, int>();
	protected ref map<SCR_ButtonBaseComponent, int> m_mLoadoutButtons = new map<SCR_ButtonBaseComponent, int>();	//!< index in the shown list
	protected ref map<SCR_ButtonBaseComponent, int> m_mSharedButtons = new map<SCR_ButtonBaseComponent, int>();	//!< index in TFP_SharedLoadouts.GetClientList()
	protected ref array<ref TFP_ArsenalLoadout> m_aMyLoadouts = {};

	// State read from the character
	protected float m_fRefreshTimer;
	protected string m_sInventorySignature;
	protected ref map<ResourceName, bool> m_mEquipped = new map<ResourceName, bool>();
	protected ref map<ResourceName, int> m_mContainerCounts = new map<ResourceName, int>();
	protected ref array<typename> m_aCarriedWells = {};
	protected ref map<string, ref array<int>> m_mAttachmentCandidates = new map<string, ref array<int>>();

	//------------------------------------------------------------------------------------------------
	static void OpenForPlayer(SCR_ArsenalComponent arsenal)
	{
		if (!arsenal)
			return;

		s_PendingArsenal = arsenal;
		GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.TFP_ArsenalMenu);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		m_Arsenal = s_PendingArsenal;
		s_PendingArsenal = null;

		m_Catalog = TFP_ArsenalCatalog.GetInstance();
		m_Character = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		if (m_Character)
		{
			m_Manager = SCR_InventoryStorageManagerComponent.Cast(m_Character.FindComponent(SCR_InventoryStorageManagerComponent));
			m_CharStorage = SCR_CharacterInventoryStorageComponent.Cast(m_Character.FindComponent(SCR_CharacterInventoryStorageComponent));
		}

		Widget root = GetRootWidget();
		m_wTitle = TextWidget.Cast(root.FindAnyWidget("Title"));
		m_wInfo = TextWidget.Cast(root.FindAnyWidget("Info"));
		m_wFeedback = TextWidget.Cast(root.FindAnyWidget("Feedback"));
		m_wSlotList = root.FindAnyWidget("SlotList");
		m_wSearchHolder = root.FindAnyWidget("SearchHolder");
		m_wItemList = root.FindAnyWidget("ItemList");
		m_wRightTabs = root.FindAnyWidget("RightTabs");
		m_wRightList = root.FindAnyWidget("RightList");
		m_wToolbar = root.FindAnyWidget("Toolbar");
		m_wPlayerRender = ItemPreviewWidget.Cast(root.FindAnyWidget("playerRender"));

		if (!m_Arsenal || !m_Catalog || !m_Character || !m_Manager || !m_wSlotList || !m_wItemList || !m_wRightList || !m_wRightTabs || !m_wToolbar)
		{
			Print("[TFP_ArsenalMenu] Menu could not be initialized (arsenal/catalog/character/layout missing)", LogLevel.ERROR);
			Close();
			return;
		}

		CreateCloseButton(root);
		CreateSearchBox();
		CreateExtraWidgets();
		ArrangeWidgets();

		GetGame().GetInputManager().AddActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		SCR_PlayerController.TFP_GetOnArsenalFeedback().Insert(OnFeedback);
		TFP_SharedLoadouts.GetOnClientChanged().Insert(OnSharedLoadoutsChanged);
		m_Arsenal.TFP_GetOnConfigChanged().Insert(OnArsenalConfigChanged);

		if (m_wTitle)
			m_wTitle.SetText("Arsenal");

		InitPreview();
		BuildToolbar();
		SelectFirstSlot();
		SetFeedback("Pick a slot on the left. Uniform, vest and backpack open their content on the right, weapons their attachments.", true);
		UpdateStatus();

		if (!m_Arsenal.TFP_IsCatalogInSync())
			SetFeedback("Warning: your mods differ from the server, items may not match", false);

		UpdateState();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();

		GetGame().GetInputManager().RemoveActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		SCR_PlayerController.TFP_GetOnArsenalFeedback().Remove(OnFeedback);
		TFP_SharedLoadouts.GetOnClientChanged().Remove(OnSharedLoadoutsChanged);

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

		string reason;
		if (!CanUseArsenal(reason))
		{
			SCR_HintManagerComponent.ShowCustomHint(reason, "Arsenal", 3);
			Close();
			return;
		}

		// Rebuild only if the gear changed (keeps hover and scroll position stable)
		if (UpdateState())
		{
			RefreshAll();
			RefreshPreview();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanUseArsenal(out string reason)
	{
		if (!m_Arsenal || !m_Arsenal.TFP_IsEnabled())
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
		// ESC first leaves the text box, a second ESC closes the menu
		if (m_SearchBox && m_SearchBox.IsInWriteMode())
			return;

		Close();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnArsenalConfigChanged()
	{
		m_mAttachmentCandidates.Clear();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnFeedback(string message, bool success)
	{
		SetFeedback(message, success);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSharedLoadoutsChanged()
	{
		if (m_bLoadoutView)
			RefreshAll();
	}

	//===================================== LAYOUT =====================================

	//------------------------------------------------------------------------------------------------
	protected void ArrangeWidgets()
	{
		float listTop = HEADER_HEIGHT + SEARCH_HEIGHT + 8;
		float contentBottom = PANEL_HEIGHT - FOOTER_HEIGHT;
		float itemLeft = MARGIN + SLOT_WIDTH + 8;
		float previewLeft = itemLeft + ITEM_WIDTH + 8;
		float rightLeft = PANEL_WIDTH - MARGIN - TABS_WIDTH - 8 - RIGHT_WIDTH;
		float previewWidth = rightLeft - 8 - previewLeft;
		float tabsLeft = PANEL_WIDTH - MARGIN - TABS_WIDTH;

		Place(m_wTitle, MARGIN, 10, 300, 44);
		Place(m_wInfo, 330, 22, 900, 30);
		Place(GetRootWidget().FindAnyWidget("SlotScroll"), MARGIN, HEADER_HEIGHT, SLOT_WIDTH, contentBottom - HEADER_HEIGHT);

		Place(m_wSearchHolder, itemLeft, HEADER_HEIGHT, ITEM_WIDTH - SORT_WIDTH - 8, SEARCH_HEIGHT);
		Place(m_wSortHolderLeft, itemLeft + ITEM_WIDTH - SORT_WIDTH, HEADER_HEIGHT, SORT_WIDTH, SEARCH_HEIGHT);
		Place(GetRootWidget().FindAnyWidget("ItemScroll"), itemLeft, listTop, ITEM_WIDTH, contentBottom - listTop);

		Place(m_wStatsPanel, previewLeft, HEADER_HEIGHT, previewWidth, STATS_HEIGHT);
		Place(m_wPlayerRender, previewLeft, HEADER_HEIGHT + STATS_HEIGHT + 8, previewWidth, contentBottom - HEADER_HEIGHT - STATS_HEIGHT - 8);

		Place(m_wRightSearchHolder, rightLeft, HEADER_HEIGHT, RIGHT_WIDTH - SORT_WIDTH - 8, SEARCH_HEIGHT);
		Place(m_wSortHolderRight, rightLeft + RIGHT_WIDTH - SORT_WIDTH, HEADER_HEIGHT, SORT_WIDTH, SEARCH_HEIGHT);
		Place(GetRootWidget().FindAnyWidget("RightScroll"), rightLeft, listTop, RIGHT_WIDTH, contentBottom - listTop);
		Place(m_wRightTabs, tabsLeft, HEADER_HEIGHT, TABS_WIDTH, contentBottom - HEADER_HEIGHT);

		Place(m_wWeightText, MARGIN, contentBottom + 6, 520, 30);
		Place(m_wItemInfoText, PANEL_WIDTH - MARGIN - 800, contentBottom + 6, 800, 30);
		Place(m_wToolbar, MARGIN, contentBottom + 42, PANEL_WIDTH - 2 * MARGIN, 48);
		Place(m_wFeedback, MARGIN, PANEL_HEIGHT - 40, PANEL_WIDTH - 2 * MARGIN, 30);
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
		m_SearchBox = CreateEditBox(m_wSearchHolder);
		if (!m_SearchBox)
			return;

		m_SearchBox.SetLabel("Search");
		m_SearchBox.m_OnChanged.Insert(OnSearchChanged);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_EditBoxComponent CreateEditBox(Widget holder)
	{
		if (!holder)
			return null;

		Widget w = GetGame().GetWorkspace().CreateWidgets(EDIT_BOX_LAYOUT, holder);
		if (!w)
			return null;

		FrameSlot.SetAnchorMin(w, 0, 0);
		FrameSlot.SetAnchorMax(w, 1, 1);
		FrameSlot.SetOffsets(w, 0, 0, 0, 0);

		return SCR_EditBoxComponent.Cast(w.FindHandler(SCR_EditBoxComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! Widgets that only exist in script: right search + sort buttons, stats panel, weight and info line
	protected void CreateExtraWidgets()
	{
		Widget panel = GetRootWidget().FindAnyWidget("Panel");
		if (!panel)
			return;

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		Color white = Color.FromInt(Color.WHITE);

		m_wRightSearchHolder = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, white, 0, panel);
		m_wSortHolderLeft = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, white, 0, panel);
		m_wSortHolderRight = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, white, 0, panel);

		m_RightSearchBox = CreateEditBox(m_wRightSearchHolder);
		if (m_RightSearchBox)
		{
			m_RightSearchBox.SetLabel("Search");
			m_RightSearchBox.m_OnChanged.Insert(OnRightSearchChanged);
		}

		m_LeftSortButton = CreateSortButton(m_wSortHolderLeft);
		if (m_LeftSortButton)
			m_LeftSortButton.m_OnClicked.Insert(OnLeftSortClicked);

		m_RightSortButton = CreateSortButton(m_wSortHolderRight);
		if (m_RightSortButton)
			m_RightSortButton.m_OnClicked.Insert(OnRightSortClicked);

		UpdateSortButtons();

		// Stats panel above the character
		m_wStatsPanel = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, white, 0, panel);
		Widget statsBackground = workspace.CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.IGNORE_CURSOR, Color.FromRGBA(0, 0, 0, 70), 0, m_wStatsPanel);
		if (statsBackground)
		{
			FrameSlot.SetAnchorMin(statsBackground, 0, 0);
			FrameSlot.SetAnchorMax(statsBackground, 1, 1);
			FrameSlot.SetOffsets(statsBackground, 0, 0, 0, 0);
		}

		for (int i = 0; i < 6; i++)
		{
			TextWidget line = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, Color.FromRGBA(225, 225, 225, 255), 1, m_wStatsPanel));
			if (!line)
				continue;

			line.SetFont(LABEL_FONT);
			line.SetExactFontSize(19);
			Place(line, 12, 6 + i * 23, 330, 24);
			m_aStatLines.Insert(line);
		}

		m_wWeightText = CreateStatusText(panel);
		m_wItemInfoText = CreateStatusText(panel);
	}

	//------------------------------------------------------------------------------------------------
	protected TextWidget CreateStatusText(Widget parent)
	{
		TextWidget text = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, Color.FromRGBA(225, 225, 225, 255), 1, parent));
		if (!text)
			return null;

		text.SetFont(LABEL_FONT);
		text.SetExactFontSize(22);
		return text;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ButtonTextComponent CreateSortButton(Widget holder)
	{
		if (!holder)
			return null;

		Widget w = GetGame().GetWorkspace().CreateWidgets(BUTTON_LAYOUT, holder);
		if (!w)
			return null;

		FrameSlot.SetAnchorMin(w, 0, 0);
		FrameSlot.SetAnchorMax(w, 1, 1);
		FrameSlot.SetOffsets(w, 0, 0, 0, 0);
		return SCR_ButtonTextComponent.Cast(w.FindHandler(SCR_ButtonTextComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSortButtons()
	{
		if (m_LeftSortButton)
			m_LeftSortButton.SetText(GetSortLabel(m_eLeftSort));

		if (m_RightSortButton)
			m_RightSortButton.SetText(GetSortLabel(m_bRightDescending));
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetSortLabel(bool descending)
	{
		if (descending)
			return "Sort: Z-A";

		return "Sort: A-Z";
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetSortLabel(TFP_EArsenalSort mode)
	{
		switch (mode)
		{
			case TFP_EArsenalSort.NAME_DESC: return "Sort: Z-A";
			case TFP_EArsenalSort.CAPACITY_DESC: return "Capacity: high";
			case TFP_EArsenalSort.CAPACITY_ASC: return "Capacity: low";
			case TFP_EArsenalSort.ARMOR_DESC: return "Armor: high";
			case TFP_EArsenalSort.ARMOR_ASC: return "Armor: low";
		}

		return "Sort: A-Z";
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasCapacity(TFP_EArsenalCategory slot)
	{
		return slot == TFP_EArsenalCategory.UNIFORM || slot == TFP_EArsenalCategory.VEST || slot == TFP_EArsenalCategory.BACKPACK;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasArmor(TFP_EArsenalCategory slot)
	{
		return slot == TFP_EArsenalCategory.HEADGEAR || slot == TFP_EArsenalCategory.UNIFORM || slot == TFP_EArsenalCategory.VEST;
	}

	//------------------------------------------------------------------------------------------------
	//! Sort modes offered for the selected slot (clicking the sort button cycles through them)
	protected array<TFP_EArsenalSort> GetSortModes()
	{
		array<TFP_EArsenalSort> modes = {TFP_EArsenalSort.NAME_ASC, TFP_EArsenalSort.NAME_DESC};
		if (!m_sSearch.IsEmpty())
			return modes;

		if (HasCapacity(m_eSlot))
		{
			modes.Insert(TFP_EArsenalSort.CAPACITY_DESC);
			modes.Insert(TFP_EArsenalSort.CAPACITY_ASC);
		}

		if (HasArmor(m_eSlot))
		{
			modes.Insert(TFP_EArsenalSort.ARMOR_DESC);
			modes.Insert(TFP_EArsenalSort.ARMOR_ASC);
		}

		return modes;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLeftSortClicked(SCR_ButtonBaseComponent button)
	{
		array<TFP_EArsenalSort> modes = GetSortModes();
		int next = (modes.Find(m_eLeftSort) + 1) % modes.Count();
		m_eLeftSort = modes[next];
		UpdateSortButtons();
		if (!m_bLoadoutView)
			RefreshItems();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRightSortClicked(SCR_ButtonBaseComponent button)
	{
		m_bRightDescending = !m_bRightDescending;
		UpdateSortButtons();
		if (!m_bLoadoutView)
			RefreshRight();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRightSearchChanged(SCR_EditBoxComponent comp, string value)
	{
		value.ToLower();
		value.TrimInPlace();
		if (value == m_sRightSearch)
			return;

		m_sRightSearch = value;
		if (!m_bLoadoutView)
			RefreshRight();
	}

	//------------------------------------------------------------------------------------------------
	//! In the gear view the box filters the item list, in the loadout view it holds the name of the loadout to save
	protected void OnSearchChanged(SCR_EditBoxComponent comp, string value)
	{
		if (m_bLoadoutView)
			return;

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

	//===================================== STATE =====================================

	//------------------------------------------------------------------------------------------------
	//! Read worn gear, container content and magazine wells. \return true if anything changed since the last call
	protected bool UpdateState()
	{
		m_mEquipped.Clear();

		string signature;
		array<typename> areas = {LoadoutHeadCoverArea, LoadoutJacketArea, LoadoutPantsArea, LoadoutVestArea, LoadoutBackpackArea, LoadoutBootsArea, LoadoutHandwearSlotArea};
		foreach (typename area : areas)
		{
			ResourceName prefab = TFP_ArsenalGear.GetPrefab(TFP_ArsenalGear.GetCloth(m_Character, area));
			if (prefab.IsEmpty())
				continue;

			m_mEquipped.Set(prefab, true);
			signature += prefab;
		}

		array<IEntity> weapons = {};
		TFP_ArsenalGear.GetWeapons(m_Character, weapons);
		foreach (IEntity weapon : weapons)
		{
			ResourceName weaponPrefab = TFP_ArsenalGear.GetPrefab(weapon);
			m_mEquipped.Set(weaponPrefab, true);
			signature += weaponPrefab;

			array<ref TFP_ArsenalAttachmentSlot> slots = {};
			TFP_ArsenalGear.GetAttachmentSlots(weapon, slots);
			foreach (TFP_ArsenalAttachmentSlot slot : slots)
			{
				signature += TFP_ArsenalGear.GetPrefab(slot.m_Attached);
			}
		}

		int container = GetContainerOfSlot(m_eSlot);
		if (container >= 0)
		{
			TFP_ArsenalGear.CountContainerItems(m_Character, container, m_mContainerCounts);
			foreach (ResourceName prefab, int count : m_mContainerCounts)
			{
				signature += prefab + count.ToString();
			}
		}
		else
		{
			m_mContainerCounts.Clear();
		}

		TFP_ArsenalCompatibility.GetCarriedMagazineWells(m_Character, m_aCarriedWells);

		if (signature == m_sInventorySignature)
			return false;

		m_sInventorySignature = signature;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return container for uniform/vest/backpack slots, otherwise -1
	protected static int GetContainerOfSlot(TFP_EArsenalCategory slot)
	{
		switch (slot)
		{
			case TFP_EArsenalCategory.UNIFORM: return TFP_EArsenalContainer.UNIFORM;
			case TFP_EArsenalCategory.VEST: return TFP_EArsenalContainer.VEST;
			case TFP_EArsenalCategory.BACKPACK: return TFP_EArsenalContainer.BACKPACK;
		}

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	protected static array<TFP_EArsenalCategory> GetSlots()
	{
		array<TFP_EArsenalCategory> slots = {
			TFP_EArsenalCategory.PRIMARY,
			TFP_EArsenalCategory.HANDGUN,
			TFP_EArsenalCategory.LAUNCHER,
			TFP_EArsenalCategory.HEADGEAR,
			TFP_EArsenalCategory.UNIFORM,
			TFP_EArsenalCategory.VEST,
			TFP_EArsenalCategory.BACKPACK,
			TFP_EArsenalCategory.PANTS,
			TFP_EArsenalCategory.BOOTS,
			TFP_EArsenalCategory.GLOVES
		};

		return slots;
	}

	//------------------------------------------------------------------------------------------------
	protected static array<TFP_EArsenalCategory> GetContentTabs()
	{
		array<TFP_EArsenalCategory> tabs = {
			TFP_EArsenalCategory.AMMO,
			TFP_EArsenalCategory.THROWABLE,
			TFP_EArsenalCategory.EXPLOSIVE,
			TFP_EArsenalCategory.MEDICAL,
			TFP_EArsenalCategory.EQUIPMENT,
			TFP_EArsenalCategory.ATTACHMENT,
			TFP_EArsenalCategory.OTHER
		};

		return tabs;
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetTabLabel(TFP_EArsenalCategory category)
	{
		switch (category)
		{
			case TFP_EArsenalCategory.AMMO: return "Ammo";
			case TFP_EArsenalCategory.THROWABLE: return "Grenades";
			case TFP_EArsenalCategory.EXPLOSIVE: return "Explosives";
			case TFP_EArsenalCategory.MEDICAL: return "Medical";
			case TFP_EArsenalCategory.EQUIPMENT: return "Equipment";
			case TFP_EArsenalCategory.ATTACHMENT: return "Attachments";
		}

		return "Other";
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAllowed(int index)
	{
		return m_Arsenal.TFP_IsItemAllowed(index);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountAllowedInCategory(TFP_EArsenalCategory category)
	{
		int count;
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			if (m_Catalog.Get(i).m_eCategory == category && IsAllowed(i))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected void SelectFirstSlot()
	{
		foreach (TFP_EArsenalCategory slot : GetSlots())
		{
			if (CountAllowedInCategory(slot) > 0)
			{
				m_eSlot = slot;
				return;
			}
		}
	}

	//===================================== BUILD UI =====================================

	//------------------------------------------------------------------------------------------------
	protected void RefreshAll()
	{
		RefreshInfo();
		RefreshSlots();
		UpdateStatus();

		if (m_bLoadoutView)
		{
			RefreshLoadoutsLeft();
			RefreshLoadoutsRight();
			return;
		}

		RefreshItems();
		RefreshRight();
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshInfo()
	{
		if (!m_wInfo)
			return;

		string text;
		if (m_bLoadoutView)
			text = "Loadouts: save your gear, load it again, share it with everybody on the server";
		else if (m_Arsenal.TFP_GetMode() == TFP_EArsenalMode.FULL)
			text = "Full arsenal";
		else
			text = "Limited arsenal (selected by the Game Master)";

		m_wInfo.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshSlots()
	{
		ClearChildren(m_wSlotList);
		m_mSlotButtons.Clear();

		foreach (TFP_EArsenalCategory slot : GetSlots())
		{
			int total = CountAllowedInCategory(slot);
			if (total == 0)
				continue;

			string label = TFP_ArsenalCategoryHelper.GetLabel(slot);
			if (slot == m_eSlot && !m_bLoadoutView)
				label = "> " + label;

			// [icon of the worn item] [slot button]
			Widget row = CreateRow(m_wSlotList);
			if (!row)
				continue;

			CreateIcon(row, TFP_ArsenalGear.GetPrefab(GetEquippedEntity(slot)), SLOT_ICON_SIZE);

			SCR_ButtonBaseComponent button = CreateButton(row, label);
			if (!button)
				continue;

			LayoutSlot.SetSizeMode(button.GetRootWidget(), LayoutSizeMode.Fill);
			button.m_OnClicked.Insert(OnSlotClicked);
			m_mSlotButtons.Insert(button, slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Item preview render (vanilla inventory icon) inside a fixed size box. Empty prefab = empty box.
	protected void CreateIcon(Widget parent, ResourceName prefab, float size)
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		SizeLayoutWidget holder = SizeLayoutWidget.Cast(workspace.CreateWidget(WidgetType.SizeLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, parent));
		if (!holder)
			return;

		holder.EnableWidthOverride(true);
		holder.SetWidthOverride(size);
		holder.EnableHeightOverride(true);
		holder.SetHeightOverride(size);
		LayoutSlot.SetPadding(holder, 0, 2, 4, 2);

		if (prefab.IsEmpty() || !m_PreviewManager)
			return;

		ItemPreviewWidget image = ItemPreviewWidget.Cast(workspace.CreateWidget(GameWidgetType.ItemPreviewWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, Color.FromInt(Color.WHITE), 0, holder));
		if (!image)
			return;

		image.SetResolutionScale(1, 1);
		m_PreviewManager.SetPreviewItemFromPrefab(image, prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Item that is worn / carried in the slot (null if none)
	protected IEntity GetEquippedEntity(TFP_EArsenalCategory slot)
	{
		if (!m_Character)
			return null;

		int container = GetContainerOfSlot(slot);
		if (container >= 0)
			return TFP_ArsenalGear.GetContainerEntity(m_Character, container);

		if (TFP_ArsenalCategoryHelper.IsWeaponCategory(slot))
			return TFP_ArsenalGear.GetWeaponOfCategory(m_Character, slot);

		switch (slot)
		{
			case TFP_EArsenalCategory.HEADGEAR: return TFP_ArsenalGear.GetCloth(m_Character, LoadoutHeadCoverArea);
			case TFP_EArsenalCategory.PANTS: return TFP_ArsenalGear.GetCloth(m_Character, LoadoutPantsArea);
			case TFP_EArsenalCategory.BOOTS: return TFP_ArsenalGear.GetCloth(m_Character, LoadoutBootsArea);
			case TFP_EArsenalCategory.GLOVES: return TFP_ArsenalGear.GetCloth(m_Character, LoadoutHandwearSlotArea);
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSlotClicked(SCR_ButtonBaseComponent button)
	{
		int slot;
		if (!m_mSlotButtons.Find(button, slot))
			return;

		m_eSlot = slot;
		m_iSelectedItem = -1;
		if (GetSortModes().Find(m_eLeftSort) < 0)
			m_eLeftSort = TFP_EArsenalSort.NAME_ASC;

		UpdateSortButtons();
		if (m_bLoadoutView)
			SetLoadoutView(false);

		if (m_RightSearchBox && !m_sRightSearch.IsEmpty())
		{
			m_sRightSearch = string.Empty;
			m_RightSearchBox.SetValue(string.Empty);
		}

		// Selecting a slot clears the search
		if (m_SearchBox && !m_sSearch.IsEmpty())
		{
			m_sSearch = string.Empty;
			m_SearchBox.SetValue(string.Empty);
		}

		UpdateState();
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	//! Left list: items for the selected slot (icon, name, faction). One click equips.
	protected void RefreshItems()
	{
		ClearChildren(m_wItemList);
		m_mItemButtons.Clear();

		string header = TFP_ArsenalCategoryHelper.GetLabel(m_eSlot);
		if (!m_sSearch.IsEmpty())
			header = string.Format("Search: \"%1\" (all slots)", m_sSearch);

		CreateLabel(m_wItemList, header);

		array<int> indices = {};
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			TFP_ArsenalCatalogEntry entry = m_Catalog.Get(i);
			if (!IsAllowed(i) || !TFP_ArsenalCategoryHelper.IsEquipCategory(entry.m_eCategory))
				continue;

			if (m_sSearch.IsEmpty())
			{
				if (entry.m_eCategory != m_eSlot)
					continue;
			}
			else if (!MatchesSearch(entry, m_sSearch))
			{
				continue;
			}

			indices.Insert(i);
		}

		SortLeftIndices(indices);

		// Variants (e.g. rifles with different preset attachments) share a display name: tell them apart by prefab name
		map<string, int> nameCounts = new map<string, int>();
		foreach (int index : indices)
		{
			string countedName = m_Catalog.Get(index).GetDisplayName();
			nameCounts.Set(countedName, nameCounts.Get(countedName) + 1);
		}

		int shown;
		foreach (int index : indices)
		{
			if (shown >= MAX_ROWS)
				break;

			TFP_ArsenalCatalogEntry entry = m_Catalog.Get(index);
			bool equipped = m_mEquipped.Contains(entry.m_sPrefab);

			Widget row = CreateRow(m_wItemList);
			if (!row)
				continue;

			CreateIcon(row, entry.m_sPrefab, ICON_SIZE);

			string name = entry.GetDisplayName();
			if (nameCounts.Get(name) > 1)
				name += " (" + GetShortPrefabName(entry.m_sPrefab) + ")";

			if (!m_sSearch.IsEmpty())
				name += "   [" + TFP_ArsenalCategoryHelper.GetLabel(entry.m_eCategory) + "]";

			if (equipped)
				name = "> " + name;

			// Faction and stats are part of the button text: separate text widgets are not clipped by the scroll list
			name += "   [" + GetFactionTag(entry) + "]";
			string stats = GetStatsTag(entry);
			if (!stats.IsEmpty())
				name += "  " + stats;

			SCR_ButtonBaseComponent button = CreateButton(row, name);
			if (button)
			{
				LayoutSlot.SetSizeMode(button.GetRootWidget(), LayoutSizeMode.Fill);
				button.m_OnClicked.Insert(OnItemClicked);
				m_mItemButtons.Insert(button, index);
			}
			shown++;
		}

		if (shown == 0)
			CreateLabel(m_wItemList, "No items");

		if (indices.Count() > shown)
			CreateLabel(m_wItemList, string.Format("... %1 more, use the search to narrow down", indices.Count() - shown));
	}

	//------------------------------------------------------------------------------------------------
	//! File name of the prefab without path and extension
	protected static string GetShortPrefabName(ResourceName prefab)
	{
		string name = FilePath.StripPath(prefab);
		int dot = name.IndexOf(".");
		if (dot > 0)
			name = name.Substring(0, dot);

		return name;
	}

	//------------------------------------------------------------------------------------------------
	//! Short origin of the item, shown at the right end of a row (stands in for the ACE mod icon)
	protected static string GetFactionTag(TFP_ArsenalCatalogEntry entry)
	{
		if (entry.m_aFactionKeys.IsEmpty())
			return "COMMON";

		string tag = entry.m_aFactionKeys[0];
		if (entry.m_aFactionKeys.Count() > 1)
			tag += "+";

		return tag;
	}

	//------------------------------------------------------------------------------------------------
	//! Capacity / armor shown in the row for slots where those values exist
	protected string GetStatsTag(TFP_ArsenalCatalogEntry entry)
	{
		if (!m_sSearch.IsEmpty())
			return string.Empty;

		string tag;
		if (HasCapacity(m_eSlot))
			tag += "Cap " + FormatNumber(GetCapacity(entry.m_sPrefab), 1);

		if (HasArmor(m_eSlot))
		{
			if (!tag.IsEmpty())
				tag += "  ";

			tag += GetArmorText(entry.m_sPrefab);
		}

		return tag;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetCapacity(ResourceName prefab)
	{
		LoadItemStats(prefab);
		return m_mCapacityCache.Get(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Sort key: armor attribute level first, hit zone protection as a tie breaker
	protected float GetArmor(ResourceName prefab)
	{
		LoadItemStats(prefab);
		return m_mArmorCache.Get(prefab) * 1000 + m_mArmorPctCache.Get(prefab);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetArmorText(ResourceName prefab)
	{
		LoadItemStats(prefab);
		float level = m_mArmorCache.Get(prefab);
		float pct = m_mArmorPctCache.Get(prefab);
		string text = "Armor ";
		if (level > 0 && pct > 0)
			return text + FormatNumber(level, 0) + " / " + FormatNumber(pct, 0) + "%";

		if (pct > 0)
			return text + FormatNumber(pct, 0) + "%";

		return text + FormatNumber(level, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Reads container capacity (same sum as the vanilla inventory) and the armor level of an item prefab.
	//! The prefab is spawned locally for one frame and deleted again; results are cached.
	protected void LoadItemStats(ResourceName prefab)
	{
		if (m_mCapacityCache.Contains(prefab))
			return;

		float capacity, armor, armorPct;
		Resource resource;
		if (!prefab.IsEmpty())
			resource = Resource.Load(prefab);
		if (m_Character && resource && resource.IsValid())
		{
			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			m_Character.GetWorldTransform(params.Transform);
			IEntity item = GetGame().SpawnEntityPrefabLocal(resource, m_Character.GetWorld(), params);
			if (item)
			{
				BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(item.FindComponent(BaseInventoryStorageComponent));
				if (storage)
				{
					if (ClothNodeStorageComponent.Cast(storage))
					{
						array<BaseInventoryStorageComponent> subStorages = {};
						storage.GetOwnedStorages(subStorages, 1, false);
						foreach (BaseInventoryStorageComponent sub : subStorages)
						{
							if (SCR_UniversalInventoryStorageComponent.Cast(sub))
								capacity += sub.GetMaxVolumeCapacity();
						}
					}
					else
					{
						capacity = storage.GetMaxVolumeCapacity();
					}
				}

				InventoryItemComponent itemComponent = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
				if (itemComponent)
				{
					SCR_ItemAttributeCollection attributes = SCR_ItemAttributeCollection.Cast(itemComponent.GetAttributes());
					if (attributes)
					{
						SCR_ArmoredClothItemData armorData = SCR_ArmoredClothItemData.Cast(attributes.FindAttribute(SCR_ArmoredClothItemData));
						if (armorData)
							armor = armorData.m_eProtection;
					}
				}

				// Armor is stored in two ways: the SCR_ArmoredClothItemData attribute (above) and the damage
				// multipliers of the item's own armor hit zones (damage manager on the item prefab)
				int zoneCount;
				array<Managed> managers = {};
				item.FindComponents(HitZoneContainerComponent, managers);
				foreach (Managed managed : managers)
				{
					HitZoneContainerComponent container = HitZoneContainerComponent.Cast(managed);
					if (!container)
						continue;

					array<HitZone> zones = {};
					container.GetAllHitZonesInHierarchy(zones);
					foreach (HitZone zone : zones)
					{
						if (!SCR_ArmorHitZone.Cast(zone))
							continue;

						zoneCount++;
						float multiplier = zone.GetBaseDamageMultiplier() * zone.GetDamageMultiplier(EDamageType.KINETIC);
						armorPct = Math.Max(armorPct, 100 * (1 - multiplier));
					}
				}

				Print(string.Format("[TFP_Arsenal] stats %1: capacity %2, armor level %3, armor zones %4, protection %5 %%", prefab, capacity, armor, zoneCount, armorPct), LogLevel.NORMAL);
				SCR_EntityHelper.DeleteEntityAndChildren(item);
			}
		}

		m_mCapacityCache.Insert(prefab, capacity);
		m_mArmorCache.Insert(prefab, armor);
		m_mArmorPctCache.Insert(prefab, armorPct);
	}

	//------------------------------------------------------------------------------------------------
	protected void SortLeftIndices(notnull array<int> indices)
	{
		bool byCapacity = m_eLeftSort == TFP_EArsenalSort.CAPACITY_DESC || m_eLeftSort == TFP_EArsenalSort.CAPACITY_ASC;
		bool byArmor = m_eLeftSort == TFP_EArsenalSort.ARMOR_DESC || m_eLeftSort == TFP_EArsenalSort.ARMOR_ASC;
		if (!byCapacity && !byArmor)
		{
			SortIndices(indices, m_eLeftSort == TFP_EArsenalSort.NAME_DESC);
			return;
		}

		bool descending = m_eLeftSort == TFP_EArsenalSort.CAPACITY_DESC || m_eLeftSort == TFP_EArsenalSort.ARMOR_DESC;

		// Name order first, so equal values stay alphabetical (the insertion sort below is stable)
		SortIndices(indices, false);

		array<float> values = {};
		foreach (int index : indices)
		{
			ResourceName prefab = m_Catalog.Get(index).m_sPrefab;
			if (byCapacity)
				values.Insert(GetCapacity(prefab));
			else
				values.Insert(GetArmor(prefab));
		}

		for (int i = 1; i < indices.Count(); i++)
		{
			int keyIndex = indices[i];
			float keyValue = values[i];
			int j = i - 1;
			while (j >= 0 && ((descending && values[j] < keyValue) || (!descending && values[j] > keyValue)))
			{
				indices[j + 1] = indices[j];
				values[j + 1] = values[j];
				j--;
			}

			indices[j + 1] = keyIndex;
			values[j + 1] = keyValue;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Sort catalog indices by display name (insertion sort, lists have a few hundred entries at most)
	protected void SortIndices(notnull array<int> indices, bool descending)
	{
		array<string> names = {};
		foreach (int index : indices)
		{
			string name = m_Catalog.Get(index).GetDisplayName();
			name.ToLower();
			names.Insert(name);
		}

		for (int i = 1; i < indices.Count(); i++)
		{
			int keyIndex = indices[i];
			string keyName = names[i];
			int j = i - 1;
			while (j >= 0 && IsBefore(keyName, names[j], descending))
			{
				indices[j + 1] = indices[j];
				names[j + 1] = names[j];
				j--;
			}

			indices[j + 1] = keyIndex;
			names[j + 1] = keyName;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsBefore(string a, string b, bool descending)
	{
		int compare = a.Compare(b);
		if (descending)
			return compare > 0;

		return compare < 0;
	}

	//------------------------------------------------------------------------------------------------
	protected bool MatchesSearch(TFP_ArsenalCatalogEntry entry, string search)
	{
		string name = entry.GetDisplayName();
		name.ToLower();
		string prefab = entry.m_sPrefab;
		prefab.ToLower();
		return name.Contains(search) || prefab.Contains(search);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnItemClicked(SCR_ButtonBaseComponent button)
	{
		int index;
		if (!m_mItemButtons.Find(button, index))
			return;

		m_iSelectedItem = index;
		UpdateStatus();

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestItem(m_Arsenal, index, TFP_EArsenalRequest.EQUIP);
	}

	//------------------------------------------------------------------------------------------------
	//! Right column: content of the worn container or attachments of the carried weapon
	protected void RefreshRight()
	{
		ClearChildren(m_wRightTabs);
		ClearChildren(m_wRightList);
		m_mTabButtons.Clear();
		m_mAddButtons.Clear();
		m_mRemoveButtons.Clear();
		m_mAttachButtons.Clear();
		m_mAttachSlots.Clear();
		m_mDetachButtons.Clear();

		int container = GetContainerOfSlot(m_eSlot);
		if (container >= 0)
		{
			RefreshContainerPanel(container);
			return;
		}

		if (TFP_ArsenalCategoryHelper.IsWeaponCategory(m_eSlot))
		{
			RefreshWeaponPanel();
			return;
		}

		CreateLabel(m_wRightList, "Nothing to configure for this slot");
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshContainerPanel(int container)
	{
		string slotName = TFP_ArsenalCategoryHelper.GetLabel(m_eSlot);
		if (!TFP_ArsenalGear.GetContainerEntity(m_Character, container))
		{
			string lowerName = slotName;
			lowerName.ToLower();
			CreateLabel(m_wRightList, "You do not wear a " + lowerName + ". Pick one in the list on the left first.");
			return;
		}

		foreach (TFP_EArsenalCategory tab : GetContentTabs())
		{
			string label = GetTabLabel(tab);
			if (tab == m_eRightTab)
				label = "> " + label;

			SCR_ButtonBaseComponent button = CreateButton(m_wRightTabs, label);
			if (!button)
				continue;

			button.m_OnClicked.Insert(OnTabClicked);
			m_mTabButtons.Insert(button, tab);
		}

		CreateLabel(m_wRightList, slotName + ": " + GetTabLabel(m_eRightTab));

		array<int> indices = {};
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			TFP_ArsenalCatalogEntry entry = m_Catalog.Get(i);
			if (entry.m_eCategory != m_eRightTab || !IsAllowed(i))
				continue;

			if (m_eRightTab == TFP_EArsenalCategory.AMMO && m_bCompatibleMagazinesOnly && !m_aCarriedWells.IsEmpty() && !TFP_ArsenalCompatibility.IsMagazineCompatible(entry.m_sPrefab, m_aCarriedWells))
				continue;

			if (!m_sRightSearch.IsEmpty() && !MatchesSearch(entry, m_sRightSearch))
				continue;

			indices.Insert(i);
		}

		SortIndices(indices, m_bRightDescending);

		int shown;
		foreach (int index : indices)
		{
			if (shown >= MAX_ROWS)
				break;

			CreateContentRow(m_Catalog.Get(index), index);
			shown++;
		}

		if (shown == 0)
			CreateLabel(m_wRightList, "No items");

		if (indices.Count() > shown)
			CreateLabel(m_wRightList, string.Format("... %1 more, use the search to narrow down", indices.Count() - shown));
	}

	//------------------------------------------------------------------------------------------------
	//! [icon] [item name] [count] [+] [-]  (like the ACE list, count 0 is dimmed)
	protected void CreateContentRow(TFP_ArsenalCatalogEntry entry, int index)
	{
		int count = m_mContainerCounts.Get(entry.m_sPrefab);

		Widget row = CreateRow(m_wRightList);
		if (!row)
			return;

		CreateIcon(row, entry.m_sPrefab, ICON_SIZE);

		// Count is part of the name text: a separate text widget overlapped long names and is not clipped by the list
		SCR_ButtonBaseComponent nameButton = CreateButton(row, count.ToString() + "x  " + entry.GetDisplayName());
		if (nameButton)
		{
			LayoutSlot.SetSizeMode(nameButton.GetRootWidget(), LayoutSizeMode.Fill);
			nameButton.m_OnClicked.Insert(OnAddClicked);
			m_mAddButtons.Insert(nameButton, index);
		}

		SCR_ButtonBaseComponent addButton = CreateButton(row, " + ");
		if (addButton)
		{
			addButton.m_OnClicked.Insert(OnAddClicked);
			m_mAddButtons.Insert(addButton, index);
		}

		SCR_ButtonBaseComponent removeButton = CreateButton(row, " - ");
		if (removeButton)
		{
			removeButton.m_OnClicked.Insert(OnRemoveClicked);
			m_mRemoveButtons.Insert(removeButton, index);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTabClicked(SCR_ButtonBaseComponent button)
	{
		int tab;
		if (!m_mTabButtons.Find(button, tab))
			return;

		m_eRightTab = tab;
		RefreshRight();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAddClicked(SCR_ButtonBaseComponent button)
	{
		int index;
		if (!m_mAddButtons.Find(button, index))
			return;

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestItem(m_Arsenal, index, TFP_EArsenalRequest.ADD_TO_CONTAINER, GetContainerOfSlot(m_eSlot));
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRemoveClicked(SCR_ButtonBaseComponent button)
	{
		int index;
		if (!m_mRemoveButtons.Find(button, index))
			return;

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestItem(m_Arsenal, index, TFP_EArsenalRequest.REMOVE_FROM_CONTAINER, GetContainerOfSlot(m_eSlot));
	}

	//------------------------------------------------------------------------------------------------
	//! Attachment slots of the carried weapon, each with the attachments that fit
	protected void RefreshWeaponPanel()
	{
		IEntity weapon = TFP_ArsenalGear.GetWeaponOfCategory(m_Character, m_eSlot);
		if (!weapon)
		{
			string lowerSlot = TFP_ArsenalCategoryHelper.GetLabel(m_eSlot);
			lowerSlot.ToLower();
			CreateLabel(m_wRightList, "No " + lowerSlot + " equipped. Pick one in the list on the left first.");
			return;
		}

		array<ref TFP_ArsenalAttachmentSlot> slots = {};
		TFP_ArsenalGear.GetAttachmentSlots(weapon, slots);
		if (slots.IsEmpty())
		{
			CreateLabel(m_wRightList, "This weapon has no attachment slots");
			return;
		}

		BaseInventoryStorageComponent storage = TFP_ArsenalGear.GetAttachmentStorage(weapon);
		ResourceName weaponPrefab = TFP_ArsenalGear.GetPrefab(weapon);
		int shown;

		foreach (TFP_ArsenalAttachmentSlot slot : slots)
		{
			array<int> candidates = GetAttachmentCandidates(weaponPrefab, storage, slot.m_iSlotId);
			if (candidates.IsEmpty() && !slot.m_Attached)
				continue;

			string attachedName = "empty";
			ResourceName attachedPrefab = TFP_ArsenalGear.GetPrefab(slot.m_Attached);
			if (!attachedPrefab.IsEmpty())
			{
				int attachedIndex = m_Catalog.FindIndex(attachedPrefab);
				if (attachedIndex >= 0)
					attachedName = m_Catalog.Get(attachedIndex).GetDisplayName();
				else
					attachedName = attachedPrefab;
			}

			Widget row = CreateRow(m_wRightList);
			if (row)
			{
				TextWidget header = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(220, 220, 220, 255), 0, row));
				if (header)
				{
					header.SetFont(LABEL_FONT);
					header.SetExactFontSize(20);
					header.SetText(slot.m_sLabel + ": " + attachedName);
					LayoutSlot.SetSizeMode(header, LayoutSizeMode.Fill);
					LayoutSlot.SetPadding(header, 0, 10, 0, 4);
				}

				if (slot.m_Attached)
				{
					SCR_ButtonBaseComponent detach = CreateButton(row, " remove ");
					if (detach)
					{
						detach.m_OnClicked.Insert(OnDetachClicked);
						m_mDetachButtons.Insert(detach, slot.m_iSlotId);
					}
				}
			}

			foreach (int index : candidates)
			{
				if (shown >= MAX_ROWS)
					break;

				TFP_ArsenalCatalogEntry entry = m_Catalog.Get(index);
				string label = "    " + entry.GetDisplayName();
				if (entry.m_sPrefab == attachedPrefab)
					label = "  > " + entry.GetDisplayName() + "   (attached)";

				SCR_ButtonBaseComponent button = CreateButton(m_wRightList, label);
				if (!button)
					continue;

				button.m_OnClicked.Insert(OnAttachClicked);
				m_mAttachButtons.Insert(button, index);
				m_mAttachSlots.Insert(button, slot.m_iSlotId);
				shown++;
			}
		}

		if (shown == 0 && m_mDetachButtons.IsEmpty())
			CreateLabel(m_wRightList, "No attachments in this arsenal fit this weapon");
	}

	//------------------------------------------------------------------------------------------------
	//! Allowed attachments that fit into the slot (checked once per weapon prefab and slot)
	protected array<int> GetAttachmentCandidates(ResourceName weaponPrefab, BaseInventoryStorageComponent storage, int slotId)
	{
		string key = weaponPrefab + "#" + slotId.ToString();
		array<int> cached = m_mAttachmentCandidates.Get(key);
		if (cached)
			return cached;

		array<int> result = {};
		for (int i = 0, total = m_Catalog.Count(); i < total; i++)
		{
			TFP_ArsenalCatalogEntry entry = m_Catalog.Get(i);
			if (entry.m_eCategory != TFP_EArsenalCategory.ATTACHMENT || !IsAllowed(i))
				continue;

			if (m_Manager.CanInsertResourceInStorage(entry.m_sPrefab, storage, slotId))
				result.Insert(i);
		}

		m_mAttachmentCandidates.Insert(key, result);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnAttachClicked(SCR_ButtonBaseComponent button)
	{
		int index, slotId;
		if (!m_mAttachButtons.Find(button, index) || !m_mAttachSlots.Find(button, slotId))
			return;

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestItem(m_Arsenal, index, TFP_EArsenalRequest.ATTACH, m_eSlot, slotId);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDetachClicked(SCR_ButtonBaseComponent button)
	{
		int slotId;
		if (!m_mDetachButtons.Find(button, slotId))
			return;

		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestItem(m_Arsenal, -1, TFP_EArsenalRequest.DETACH, m_eSlot, slotId);
	}

	//===================================== LOADOUTS =====================================

	//------------------------------------------------------------------------------------------------
	protected void BuildToolbar()
	{
		ClearChildren(m_wToolbar);

		SCR_ButtonTextComponent button = CreateTextButton(m_wToolbar, "HIDE");
		if (button)
			button.m_OnClicked.Insert(OnHideClicked);

		button = CreateTextButton(m_wToolbar, "LOADOUTS");
		if (button)
			button.m_OnClicked.Insert(OnLoadoutsToggleClicked);

		button = CreateTextButton(m_wToolbar, "SAVE");
		if (button)
			button.m_OnClicked.Insert(OnSaveLoadoutClicked);

		button = CreateTextButton(m_wToolbar, "EXPORT");
		if (button)
			button.m_OnClicked.Insert(OnExportClicked);

		button = CreateTextButton(m_wToolbar, "IMPORT");
		if (button)
			button.m_OnClicked.Insert(OnImportClicked);

		m_MagazineFilterButton = CreateTextButton(m_wToolbar, "");
		if (m_MagazineFilterButton)
			m_MagazineFilterButton.m_OnClicked.Insert(OnMagazineFilterClicked);

		button = CreateTextButton(m_wToolbar, "TRY");
		if (button)
			button.m_OnClicked.Insert(OnTryClicked);

		UpdateMagazineFilterButton();
	}

	//------------------------------------------------------------------------------------------------
	//! Hides every panel so only the character is visible; press again to bring them back
	protected void OnHideClicked(SCR_ButtonBaseComponent button)
	{
		m_bHidden = !m_bHidden;

		array<Widget> panels = {
			GetRootWidget().FindAnyWidget("SlotScroll"),
			m_wSearchHolder,
			m_wSortHolderLeft,
			GetRootWidget().FindAnyWidget("ItemScroll"),
			m_wStatsPanel,
			m_wRightSearchHolder,
			m_wSortHolderRight,
			GetRootWidget().FindAnyWidget("RightScroll"),
			m_wRightTabs
		};

		foreach (Widget panel : panels)
		{
			if (panel)
				panel.SetVisible(!m_bHidden);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLoadoutsToggleClicked(SCR_ButtonBaseComponent button)
	{
		SetLoadoutView(!m_bLoadoutView);
		RefreshAll();
	}

	//------------------------------------------------------------------------------------------------
	//! Closes the arsenal so the gear can be tried out right away (ACE: TRY)
	protected void OnTryClicked(SCR_ButtonBaseComponent button)
	{
		Close();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMagazineFilterClicked(SCR_ButtonBaseComponent button)
	{
		m_bCompatibleMagazinesOnly = !m_bCompatibleMagazinesOnly;
		UpdateMagazineFilterButton();
		if (!m_bLoadoutView)
			RefreshRight();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateMagazineFilterButton()
	{
		if (!m_MagazineFilterButton)
			return;

		if (m_bCompatibleMagazinesOnly)
			m_MagazineFilterButton.SetText("ITEMS: MY WEAPONS");
		else
			m_MagazineFilterButton.SetText("ITEMS: ALL");
	}

	//===================================== STATUS =====================================

	//------------------------------------------------------------------------------------------------
	protected static string FormatNumber(float value, int decimals)
	{
		float factor = Math.Pow(10, decimals);
		return string.Format("%1", Math.Round(value * factor) / factor);
	}

	//------------------------------------------------------------------------------------------------
	//! Stats panel, total weight and info line. Only values the vanilla API exposes are shown.
	protected void UpdateStatus()
	{
		if (!m_Character || !m_Catalog)
			return;

		// Total weight of everything the character carries
		if (m_wWeightText && m_Manager)
		{
			float kg = m_Manager.GetTotalWeightOfAllStorages();
			m_wWeightText.SetText("Weight: " + FormatNumber(kg, 2) + " kg (" + FormatNumber(kg * 2.20462, 2) + " lb)");
		}

		// Item of the selected slot: the worn one, or the picked one if it is not worn yet
		IEntity equipped = GetEquippedEntity(m_eSlot);
		ResourceName prefab = TFP_ArsenalGear.GetPrefab(equipped);
		int index = -1;
		if (m_iSelectedItem >= 0 && m_Catalog.Get(m_iSelectedItem) && m_Catalog.Get(m_iSelectedItem).m_eCategory == m_eSlot)
			index = m_iSelectedItem;
		else if (!prefab.IsEmpty())
			index = m_Catalog.FindIndex(prefab);

		string name = "<Empty>";
		if (index >= 0)
			name = m_Catalog.Get(index).GetDisplayName();
		else if (!prefab.IsEmpty())
			name = prefab;

		array<string> lines = {};
		lines.Insert(TFP_ArsenalCategoryHelper.GetLabel(m_eSlot) + ": " + name);

		if (equipped)
		{
			if (TFP_ArsenalCategoryHelper.IsWeaponCategory(m_eSlot))
			{
				BaseWeaponComponent weapon = BaseWeaponComponent.Cast(equipped.FindComponent(BaseWeaponComponent));
				BaseMuzzleComponent muzzle;
				if (weapon)
					muzzle = weapon.GetCurrentMuzzle();

				BaseFireMode fireMode;
				if (muzzle)
					fireMode = muzzle.GetCurrentFireMode();

				if (fireMode && fireMode.GetShotSpan() > 0)
					lines.Insert("Rate of fire: " + FormatNumber(60 / fireMode.GetShotSpan(), 0) + " rpm");

				if (weapon)
					lines.Insert("Fire mode: " + weapon.GetCurrentFireModeName());
			}

			int container = GetContainerOfSlot(m_eSlot);
			if (container >= 0)
			{
				BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(equipped.FindComponent(BaseInventoryStorageComponent));
				if (storage && storage.GetMaxVolumeCapacity() > 0)
					lines.Insert("Load: " + FormatNumber(100 * storage.GetOccupiedSpace() / storage.GetMaxVolumeCapacity(), 0) + " %");
			}
		}

		if (!prefab.IsEmpty() && m_CharStorage)
			lines.Insert("Weight: " + FormatNumber(m_CharStorage.GetWeightFromResource(prefab), 2) + " kg");

		if (!prefab.IsEmpty() && HasArmor(m_eSlot))
			lines.Insert(GetArmorText(prefab));

		for (int i = 0; i < m_aStatLines.Count(); i++)
		{
			if (i < lines.Count())
				m_aStatLines[i].SetText(lines[i]);
			else
				m_aStatLines[i].SetText("");
		}

		if (m_wItemInfoText)
		{
			if (index >= 0)
				m_wItemInfoText.SetText(name + " - " + GetFactionTag(m_Catalog.Get(index)));
			else
				m_wItemInfoText.SetText("");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The search box doubles as the name box of the loadout view
	protected void SetLoadoutView(bool enabled)
	{
		if (m_bLoadoutView == enabled)
			return;

		m_bLoadoutView = enabled;
		if (m_SearchBox)
		{
			m_SearchBox.SetValue(string.Empty);
			if (enabled)
				m_SearchBox.SetLabel("Name for the new loadout");
			else
				m_SearchBox.SetLabel("Search");
		}

		m_sSearch = string.Empty;

		if (enabled)
		{
			SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
			if (playerController)
				playerController.TFP_Arsenal_RequestSharedList();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Left/middle column of the loadout view: loadouts saved on this computer
	protected void RefreshLoadoutsLeft()
	{
		ClearChildren(m_wItemList);
		m_mLoadoutButtons.Clear();
		TFP_ArsenalLoadoutStore.Load(m_aMyLoadouts);

		CreateLabel(m_wItemList, "My loadouts (click = load)");
		if (m_aMyLoadouts.IsEmpty())
			CreateLabel(m_wItemList, "None yet. Type a name above and press \"Save loadout\".");

		for (int i = 0; i < m_aMyLoadouts.Count(); i++)
		{
			TFP_ArsenalLoadout loadout = m_aMyLoadouts[i];
			Widget row = CreateRow(m_wItemList);
			if (!row)
				continue;

			SCR_ButtonBaseComponent load = CreateButton(row, string.Format("%1   (%2 items)", loadout.m_sName, loadout.CountItems()));
			if (load)
			{
				LayoutSlot.SetSizeMode(load.GetRootWidget(), LayoutSizeMode.Fill);
				load.m_OnClicked.Insert(OnLoadMyLoadoutClicked);
				m_mLoadoutButtons.Insert(load, i);
			}

			SCR_ButtonBaseComponent share = CreateButton(row, " share ");
			if (share)
			{
				share.m_OnClicked.Insert(OnShareClicked);
				m_mLoadoutButtons.Insert(share, i);
			}

			SCR_ButtonBaseComponent remove = CreateButton(row, " X ");
			if (remove)
			{
				remove.m_OnClicked.Insert(OnDeleteMyLoadoutClicked);
				m_mLoadoutButtons.Insert(remove, i);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Right column of the loadout view: loadouts that were shared on the server
	protected void RefreshLoadoutsRight()
	{
		ClearChildren(m_wRightTabs);
		ClearChildren(m_wRightList);
		m_mSharedButtons.Clear();

		SCR_ButtonBaseComponent refresh = CreateButton(m_wRightTabs, "Refresh");
		if (refresh)
			refresh.m_OnClicked.Insert(OnRefreshSharedClicked);

		CreateLabel(m_wRightList, "Shared on the server (click = load)");

		array<ref TFP_ArsenalLoadout> shared = TFP_SharedLoadouts.GetClientList();
		if (shared.IsEmpty())
			CreateLabel(m_wRightList, "Nobody shared a loadout yet. Use \"share\" on one of yours.");

		for (int i = 0; i < shared.Count(); i++)
		{
			TFP_ArsenalLoadout loadout = shared[i];
			Widget row = CreateRow(m_wRightList);
			if (!row)
				continue;

			SCR_ButtonBaseComponent load = CreateButton(row, string.Format("%1   by %2 (%3 items)", loadout.m_sName, loadout.m_sAuthor, loadout.CountItems()));
			if (load)
			{
				LayoutSlot.SetSizeMode(load.GetRootWidget(), LayoutSizeMode.Fill);
				load.m_OnClicked.Insert(OnLoadSharedClicked);
				m_mSharedButtons.Insert(load, i);
			}

			SCR_ButtonBaseComponent copy = CreateButton(row, " keep ");
			if (copy)
			{
				copy.m_OnClicked.Insert(OnKeepSharedClicked);
				m_mSharedButtons.Insert(copy, i);
			}

			SCR_ButtonBaseComponent remove = CreateButton(row, " X ");
			if (remove)
			{
				remove.m_OnClicked.Insert(OnDeleteSharedClicked);
				m_mSharedButtons.Insert(remove, i);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected TFP_ArsenalLoadout GetMyLoadout(SCR_ButtonBaseComponent button)
	{
		int index;
		if (!m_mLoadoutButtons.Find(button, index) || !m_aMyLoadouts.IsIndexValid(index))
			return null;

		return m_aMyLoadouts[index];
	}

	//------------------------------------------------------------------------------------------------
	protected TFP_ArsenalLoadout GetSharedLoadout(SCR_ButtonBaseComponent button)
	{
		int index;
		array<ref TFP_ArsenalLoadout> shared = TFP_SharedLoadouts.GetClientList();
		if (!m_mSharedButtons.Find(button, index) || !shared.IsIndexValid(index))
			return null;

		return shared[index];
	}

	//------------------------------------------------------------------------------------------------
	protected void LoadLoadout(TFP_ArsenalLoadout loadout)
	{
		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (!playerController || !loadout)
			return;

		playerController.TFP_Arsenal_RequestLoadout(m_Arsenal, loadout.m_sName, loadout.m_aLines);
		SetFeedback("Loading \"" + loadout.m_sName + "\" ...", true);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLoadMyLoadoutClicked(SCR_ButtonBaseComponent button)
	{
		LoadLoadout(GetMyLoadout(button));
	}

	//------------------------------------------------------------------------------------------------
	protected void OnLoadSharedClicked(SCR_ButtonBaseComponent button)
	{
		LoadLoadout(GetSharedLoadout(button));
	}

	//------------------------------------------------------------------------------------------------
	protected void OnShareClicked(SCR_ButtonBaseComponent button)
	{
		TFP_ArsenalLoadout loadout = GetMyLoadout(button);
		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (!loadout || !playerController)
			return;

		playerController.TFP_Arsenal_ShareLoadout(loadout.m_sName, loadout.m_aLines);
		playerController.TFP_Arsenal_RequestSharedList();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDeleteMyLoadoutClicked(SCR_ButtonBaseComponent button)
	{
		TFP_ArsenalLoadout loadout = GetMyLoadout(button);
		if (!loadout)
			return;

		TFP_ArsenalLoadoutStore.Delete(loadout.m_sName);
		SetFeedback("Removed \"" + loadout.m_sName + "\" from your loadouts", true);
		RefreshLoadoutsLeft();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnKeepSharedClicked(SCR_ButtonBaseComponent button)
	{
		TFP_ArsenalLoadout loadout = GetSharedLoadout(button);
		if (!loadout)
			return;

		TFP_ArsenalLoadout copy = new TFP_ArsenalLoadout();
		copy.m_sName = loadout.m_sName;
		copy.m_aLines.Copy(loadout.m_aLines);

		if (TFP_ArsenalLoadoutStore.Add(copy))
			SetFeedback("Saved \"" + copy.m_sName + "\" to your loadouts", true);
		else
			SetFeedback("Could not save the loadout", false);

		RefreshLoadoutsLeft();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDeleteSharedClicked(SCR_ButtonBaseComponent button)
	{
		TFP_ArsenalLoadout loadout = GetSharedLoadout(button);
		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (loadout && playerController)
			playerController.TFP_Arsenal_DeleteShared(loadout.m_iId);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRefreshSharedClicked(SCR_ButtonBaseComponent button)
	{
		SCR_PlayerController playerController = SCR_PlayerController.TFP_GetLocal();
		if (playerController)
			playerController.TFP_Arsenal_RequestSharedList();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnSaveLoadoutClicked(SCR_ButtonBaseComponent button)
	{
		string name;
		if (m_bLoadoutView && m_SearchBox)
			name = m_SearchBox.GetValue();

		name = TFP_ArsenalLoadout.SanitizeName(name);
		if (name.IsEmpty())
		{
			// No name typed: open the loadout view so the name can be entered
			if (!m_bLoadoutView)
			{
				SetLoadoutView(true);
				RefreshAll();
			}

			SetFeedback("Type a name for the loadout in the box at the top, then press \"Save loadout\" again", false);
			return;
		}

		TFP_ArsenalLoadout loadout = TFP_ArsenalLoadout.Capture(m_Character, name);
		if (!loadout || !TFP_ArsenalLoadoutStore.Add(loadout))
		{
			SetFeedback("Could not save the loadout", false);
			return;
		}

		SetFeedback(string.Format("Saved \"%1\" (%2 items)", loadout.m_sName, loadout.CountItems()), true);
		if (m_SearchBox)
			m_SearchBox.SetValue(string.Empty);

		if (m_bLoadoutView)
			RefreshLoadoutsLeft();
	}

	//------------------------------------------------------------------------------------------------
	//! Copy the current gear as text to the clipboard (paste it anywhere: chat, Discord, a file)
	protected void OnExportClicked(SCR_ButtonBaseComponent button)
	{
		TFP_ArsenalLoadout loadout = TFP_ArsenalLoadout.Capture(m_Character, "Exported loadout");
		if (!loadout)
			return;

		string text = "TFPLOADOUT@" + loadout.m_sName;
		foreach (string line : loadout.m_aLines)
		{
			text += ";" + line;
		}

		System.ExportToClipboard(text);
		SetFeedback("Current gear copied to the clipboard", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Read a loadout from the clipboard and add it to the own loadouts
	protected void OnImportClicked(SCR_ButtonBaseComponent button)
	{
		string text = System.ImportFromClipboard();
		text.TrimInPlace();

		array<string> parts = {};
		text.Split(";", parts, true);
		if (parts.Count() < 2 || !parts[0].StartsWith("TFPLOADOUT@"))
		{
			SetFeedback("The clipboard does not contain an exported loadout", false);
			return;
		}

		TFP_ArsenalLoadout loadout = new TFP_ArsenalLoadout();
		loadout.m_sName = TFP_ArsenalLoadout.SanitizeName(parts[0].Substring(11, parts[0].Length() - 11));
		for (int i = 1; i < parts.Count(); i++)
		{
			loadout.m_aLines.Insert(parts[i]);
		}

		string name;
		if (m_bLoadoutView && m_SearchBox)
			name = TFP_ArsenalLoadout.SanitizeName(m_SearchBox.GetValue());

		if (!name.IsEmpty())
			loadout.m_sName = name;

		if (loadout.m_sName.IsEmpty() || !TFP_ArsenalLoadout.Validate(loadout.m_aLines) || !TFP_ArsenalLoadoutStore.Add(loadout))
		{
			SetFeedback("The clipboard text is not a valid loadout", false);
			return;
		}

		SetFeedback(string.Format("Imported \"%1\"", loadout.m_sName), true);
		if (m_bLoadoutView)
			RefreshLoadoutsLeft();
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
	//! Horizontal row inside a vertical list
	protected Widget CreateRow(Widget parent)
	{
		Widget row = GetGame().GetWorkspace().CreateWidget(WidgetType.HorizontalLayoutWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, parent);
		if (row)
			LayoutSlot.SetHorizontalAlign(row, LayoutHorizontalAlign.Stretch);

		return row;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ButtonBaseComponent CreateButton(Widget parent, string text)
	{
		return CreateTextButton(parent, text);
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
