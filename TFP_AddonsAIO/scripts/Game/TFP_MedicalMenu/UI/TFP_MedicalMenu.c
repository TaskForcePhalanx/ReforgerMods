//------------------------------------------------------------------------------------------------
//! Click handler for the X button in the top right corner of the menu
class TFP_MedicalMenuCloseHandler : ScriptedWidgetEventHandler
{
	TFP_MedicalMenu m_Menu;

	//------------------------------------------------------------------------------------------------
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button == 0 && m_Menu)
			m_Menu.Close();

		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Medical menu (ACE3 style) for treating another character directly from the medic's inventory.
//!
//! Left:  schematic body figure of the patient, click a body part to select it
//! Right: items from the medic's inventory that can be applied to the selected body part
//!
//! Opened via the vanilla "Inspect casualty" action (see SCR_InspectCasualtyUserAction.c)
class TFP_MedicalMenu : ChimeraMenuBase
{
	//! Vanilla text button, reused so no own button layout is needed
	protected static const ResourceName BUTTON_LAYOUT = "{D27D044A8145DC7C}UI/layouts/WidgetLibrary/Buttons/WLib_ButtonTextUnderlined.layout";

	//! Same font as the rest of the menu (widgets created from script have no font set otherwise)
	protected static const ResourceName LABEL_FONT = "{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt";
	protected static const ResourceName REGULAR_FONT = "{3E7733BAC8C831F6}UI/Fonts/RobotoCondensed/RobotoCondensed_Regular.fnt";

	//! Must match the Panel size in TFP_MedicalMenu.layout (panel is centered on screen)
	protected static const float PANEL_WIDTH = 1100;
	protected static const float PANEL_HEIGHT = 680;
	protected static const float CLOSE_BUTTON_SIZE = 40;

	//! How often the patient state is re-read (seconds)
	protected static const float REFRESH_INTERVAL = 0.5;

	protected static SCR_ChimeraCharacter s_PendingTarget;

	protected SCR_ChimeraCharacter m_User;
	protected SCR_ChimeraCharacter m_Target;
	protected ECharacterHitZoneGroup m_eSelectedGroup;

	protected TextWidget m_wTitle;
	protected TextWidget m_wPatientStatus;
	protected TextWidget m_wFeedback;
	protected Widget m_wColumns;
	protected Widget m_wItemList;

	protected ref TFP_MedicalBodyFigure m_BodyFigure;
	protected ref TFP_MedicalMenuCloseHandler m_CloseHandler;

	protected ref map<SCR_ButtonBaseComponent, IEntity> m_mItemButtons = new map<SCR_ButtonBaseComponent, IEntity>();
	protected SCR_ButtonBaseComponent m_RemoveTourniquetButton;
	protected SCR_ButtonBaseComponent m_ReviveButton;
	protected SCR_ButtonBaseComponent m_CPRButton;

	protected float m_fRefreshTimer;

	//! Treatment history: how often it is requested from the server and how many lines are shown
	protected static const float HISTORY_INTERVAL = 2.0;
	protected static const int HISTORY_LINES = 6;
	protected float m_fHistoryTimer;
	protected ref array<TextWidget> m_aHistoryLabels = {};
	protected string m_sLastStateSignature;

	//------------------------------------------------------------------------------------------------
	//! Open the menu for the given patient
	static void OpenFor(SCR_ChimeraCharacter target)
	{
		if (!target)
			return;

		s_PendingTarget = target;
		GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.TFP_MedicalMenu);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		m_User = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalControlledEntity());
		m_Target = s_PendingTarget;
		s_PendingTarget = null;

		Widget root = GetRootWidget();
		m_wTitle = TextWidget.Cast(root.FindAnyWidget("Title"));
		m_wPatientStatus = TextWidget.Cast(root.FindAnyWidget("PatientStatus"));
		m_wFeedback = TextWidget.Cast(root.FindAnyWidget("Feedback"));
		m_wColumns = root.FindAnyWidget("Columns");
		m_wItemList = root.FindAnyWidget("ItemList");

		if (!m_User || !m_Target || !m_wColumns || !m_wItemList)
		{
			Print("[TFP_MedicalMenu] Menu could not be initialized (user/target/layout missing)", LogLevel.ERROR);
			Close();
			return;
		}

		ApplyVanillaStyle(root);

		// Item list takes the space right of the body figure
		FrameSlot.SetAnchorMin(m_wItemList, 0, 0);
		FrameSlot.SetAnchorMax(m_wItemList, 1, 1);
		FrameSlot.SetOffsets(m_wItemList, TFP_MedicalBodyFigure.WIDTH + 60, 0, 0, 0);

		m_BodyFigure = new TFP_MedicalBodyFigure(m_wColumns, this);
		CreateCloseButton(root);

		GetGame().GetInputManager().AddActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		TFP_MedicalTreatment.GetOnFeedback().Insert(OnTreatmentFeedback);

		m_eSelectedGroup = SelectDefaultGroup();
		TFP_MedicalHistory.ClearClientData();
		RequestHistory();
		SetFeedback("Click a body part, then click an item", true);
		Refresh(true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();

		GetGame().GetInputManager().RemoveActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		TFP_MedicalTreatment.GetOnFeedback().Remove(OnTreatmentFeedback);
		TFP_MedicalHistory.ClearClientData();
	}

	//------------------------------------------------------------------------------------------------
	protected void RequestHistory()
	{
		SCR_PlayerController playerController = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (playerController)
			playerController.TFP_RequestHistory(m_Target);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);

		if (m_BodyFigure)
			m_BodyFigure.UpdateHover();

		m_fRefreshTimer += tDelta;
		if (m_fRefreshTimer < REFRESH_INTERVAL)
			return;

		m_fRefreshTimer = 0;

		m_fHistoryTimer += REFRESH_INTERVAL;
		if (m_fHistoryTimer >= HISTORY_INTERVAL)
		{
			m_fHistoryTimer = 0;
			RequestHistory();
		}

		string reason;
		if (!TFP_MedicalMenuUtils.CanTreat(m_User, m_Target, reason))
		{
			SCR_HintManagerComponent.ShowCustomHint(reason, "Medical Menu", 3);
			Close();
			return;
		}

		Refresh(false);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBack()
	{
		Close();
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the body figure when a body part was clicked
	void SelectBodyPart(ECharacterHitZoneGroup group)
	{
		m_eSelectedGroup = group;
		Refresh(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the body figure on hover changes
	void RefreshBodyFigure()
	{
		if (!m_BodyFigure)
			return;

		m_BodyFigure.SetSelected(m_eSelectedGroup);
		m_BodyFigure.Update(TFP_MedicalMenuUtils.GetDamageManager(m_Target));
	}

	//------------------------------------------------------------------------------------------------
	//! Start with the body part that bleeds the most, otherwise the most damaged one
	protected ECharacterHitZoneGroup SelectDefaultGroup()
	{
		SCR_CharacterDamageManagerComponent damageMan = TFP_MedicalMenuUtils.GetDamageManager(m_Target);
		if (!damageMan)
			return ECharacterHitZoneGroup.UPPERTORSO;

		ECharacterHitZoneGroup best = ECharacterHitZoneGroup.UPPERTORSO;
		float bestBleeding;
		float lowestHealth = 1;
		foreach (ECharacterHitZoneGroup group : TFP_MedicalMenuUtils.BODY_PARTS)
		{
			float bleeding = damageMan.GetGroupDamageOverTime(group, EDamageType.BLEEDING);
			if (bleeding > bestBleeding)
			{
				bestBleeding = bleeding;
				best = group;
				continue;
			}

			if (bestBleeding > 0)
				continue;

			float health = damageMan.GetGroupHealthScaled(group);
			if (health < lowestHealth)
			{
				lowestHealth = health;
				best = group;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Update figure every time, rebuild the item list only when something changed (keeps hover stable)
	protected void Refresh(bool force)
	{
		SCR_CharacterDamageManagerComponent damageMan = TFP_MedicalMenuUtils.GetDamageManager(m_Target);
		if (!damageMan)
			return;

		if (m_wPatientStatus)
			m_wPatientStatus.SetText(TFP_MedicalMenuUtils.GetPatientSummary(m_Target));

		RefreshBodyFigure();

		array<ref TFP_MedicalItemEntry> items = {};
		TFP_MedicalMenuUtils.FindApplicableItems(m_User, m_Target, m_eSelectedGroup, items);

		string signature = m_eSelectedGroup.ToString() + "|" + TFP_MedicalMenuUtils.GetBodyPartLabel(damageMan, m_eSelectedGroup) + "|" + damageMan.TFP_IsDowned().ToString() + damageMan.TFP_GetPulse().ToString() + damageMan.TFP_IsCPRActive().ToString();
		if (damageMan.TFP_GetPulse() == 0 && !damageMan.TFP_IsCPRActive())
			signature += "|" + Math.Round(damageMan.TFP_GetArrestRemaining()).ToString();

		foreach (TFP_MedicalItemEntry entry : items)
		{
			signature += "|" + entry.m_sName + entry.m_iCount.ToString();
		}

		array<ref TFP_MedicalHistoryEntry> history = TFP_MedicalHistory.GetClientEntries(m_Target);
		for (int h = 0; h < history.Count() && h < HISTORY_LINES; h++)
		{
			signature += "|H" + history[h].m_sMedic + history[h].m_sText;
		}

		if (!force && signature == m_sLastStateSignature)
		{
			UpdateHistoryAges(history);
			return;
		}

		m_sLastStateSignature = signature;
		RebuildItems(damageMan, items, history);
	}

	//------------------------------------------------------------------------------------------------
	protected static string FormatHistoryLine(TFP_MedicalHistoryEntry entry)
	{
		return "[" + TFP_MedicalHistory.FormatAge(entry.GetClientAgeSec()) + "]  " + entry.m_sMedic + ": " + entry.m_sText;
	}

	//------------------------------------------------------------------------------------------------
	//! Ages tick up without rebuilding the list
	protected void UpdateHistoryAges(array<ref TFP_MedicalHistoryEntry> history)
	{
		for (int i = 0; i < m_aHistoryLabels.Count() && i < history.Count(); i++)
		{
			if (m_aHistoryLabels[i])
				m_aHistoryLabels[i].SetText(FormatHistoryLine(history[i]));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! ACE3 style treatment history below the item list: newest first
	protected void CreateHistory(array<ref TFP_MedicalHistoryEntry> history)
	{
		m_aHistoryLabels.Clear();

		CreateSubHeader(m_wItemList, "Treatment history");
		if (history.IsEmpty())
		{
			CreateHistoryLine("No treatments recorded");
			return;
		}

		for (int i = 0; i < history.Count() && i < HISTORY_LINES; i++)
		{
			m_aHistoryLabels.Insert(CreateHistoryLine(FormatHistoryLine(history[i])));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected TextWidget CreateHistoryLine(string text)
	{
		TextWidget label = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, UIColors.NEUTRAL_ACTIVE_STANDBY, 0, m_wItemList));
		if (!label)
			return null;

		label.SetFont(REGULAR_FONT);
		label.SetExactFontSize(19);
		label.SetText(text);
		LayoutSlot.SetPadding(label, 4, 1, 0, 1);
		return label;
	}

	//------------------------------------------------------------------------------------------------
	protected void RebuildItems(SCR_CharacterDamageManagerComponent damageMan, array<ref TFP_MedicalItemEntry> items, array<ref TFP_MedicalHistoryEntry> history)
	{
		ClearChildren(m_wItemList);
		m_aHistoryLabels.Clear();
		m_mItemButtons.Clear();
		m_RemoveTourniquetButton = null;
		m_ReviveButton = null;
		m_CPRButton = null;

		// TFP down system: revive button for downed patients (server checks bleeding / blood rules)
		if (damageMan.TFP_IsDowned())
		{
			// No pulse: CPR first, a revive is only possible with a heartbeat
			if (damageMan.TFP_GetPulse() == 0)
			{
				if (damageMan.TFP_IsCPRActive())
					m_CPRButton = CreateButton(m_wItemList, "Stop CPR");
				else
					m_CPRButton = CreateButton(m_wItemList, "Start CPR");

				if (m_CPRButton)
					m_CPRButton.m_OnClicked.Insert(OnCPRClicked);
			}

			m_ReviveButton = CreateButton(m_wItemList, "Slap patient");
			if (m_ReviveButton)
				m_ReviveButton.m_OnClicked.Insert(OnReviveClicked);
		}

		// e.g. "Left leg  33%  | BLEEDING"
		CreateHeaderRow(m_wItemList, TFP_MedicalMenuUtils.GetBodyPartLabel(damageMan, m_eSelectedGroup));
		CreateSubHeader(m_wItemList, "Treatment");

		if (damageMan.GetGroupTourniquetted(m_eSelectedGroup))
		{
			m_RemoveTourniquetButton = CreateButton(m_wItemList, "Remove tourniquet");
			if (m_RemoveTourniquetButton)
				m_RemoveTourniquetButton.m_OnClicked.Insert(OnRemoveTourniquetClicked);
		}

		if (items.IsEmpty())
		{
			CreateLabel(m_wItemList, "No applicable items in inventory");
			CreateHistory(history);
			return;
		}

		foreach (TFP_MedicalItemEntry entry : items)
		{
			string label = entry.m_sName;
			if (entry.m_iCount > 1)
				label += " (" + entry.m_iCount.ToString() + ")";

			SCR_ButtonBaseComponent button = CreateButton(m_wItemList, label);
			if (!button)
				continue;

			button.m_OnClicked.Insert(OnItemClicked);
			m_mItemButtons.Insert(button, entry.m_Item);
		}

		CreateHistory(history);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnItemClicked(SCR_ButtonBaseComponent button)
	{
		IEntity item;
		if (!m_mItemButtons.Find(button, item) || !item)
			return;

		TFP_MedicalTreatment.RequestApplyItem(m_User, m_Target, m_eSelectedGroup, item);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnRemoveTourniquetClicked(SCR_ButtonBaseComponent button)
	{
		TFP_MedicalTreatment.RequestRemoveTourniquet(m_User, m_Target, m_eSelectedGroup);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCPRClicked(SCR_ButtonBaseComponent button)
	{
		SCR_PlayerController playerController = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!playerController)
			return;

		SCR_CharacterDamageManagerComponent damageMan = TFP_MedicalMenuUtils.GetDamageManager(m_Target);
		if (damageMan && damageMan.TFP_IsCPRActive())
			playerController.TFP_RequestStopCPR(m_Target);
		else
			playerController.TFP_RequestCPR(m_Target);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnReviveClicked(SCR_ButtonBaseComponent button)
	{
		SCR_PlayerController playerController = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!playerController)
			return;

		playerController.TFP_RequestRevive(m_Target);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTreatmentFeedback(string message, bool success)
	{
		SetFeedback(message, success);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetFeedback(string message, bool success)
	{
		if (!m_wFeedback)
			return;

		m_wFeedback.SetText(message);
		if (success)
			m_wFeedback.SetColor(UIColors.CONFIRM);
		else
			m_wFeedback.SetColor(UIColors.WARNING);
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

		Widget background = workspace.CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.IGNORE_CURSOR, UIColors.BACKGROUND_HOVERED, 1, container);
		FrameSlot.SetAnchorMin(background, 0, 0);
		FrameSlot.SetAnchorMax(background, 1, 1);
		FrameSlot.SetOffsets(background, 0, 0, 0, 0);

		TextWidget text = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, UIColors.CONTRAST_COLOR, 2, container));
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

		m_CloseHandler = new TFP_MedicalMenuCloseHandler();
		m_CloseHandler.m_Menu = this;
		button.AddHandler(m_CloseHandler);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ButtonBaseComponent CreateButton(Widget parent, string text)
	{
		Widget w = GetGame().GetWorkspace().CreateWidgets(BUTTON_LAYOUT, parent);
		if (!w)
			return null;

		LayoutSlot.SetPadding(w, 0, 2, 0, 2);
		LayoutSlot.SetHorizontalAlign(w, LayoutHorizontalAlign.Stretch);

		SCR_ButtonTextComponent textButton = SCR_ButtonTextComponent.Cast(w.FindHandler(SCR_ButtonTextComponent));
		if (textButton)
			textButton.SetText(text);

		return SCR_ButtonBaseComponent.Cast(w.FindHandler(SCR_ButtonBaseComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected void CreateLabel(Widget parent, string text)
	{
		TextWidget label = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, UIColors.NEUTRAL_ACTIVE_STANDBY, 0, parent));
		if (!label)
			return;

		label.SetFont(REGULAR_FONT);
		label.SetExactFontSize(22);
		label.SetText(text);
		LayoutSlot.SetPadding(label, 16, 8, 0, 8);
	}

	//------------------------------------------------------------------------------------------------
	//! Header row in the vanilla attribute style: orange tinted translucent bar
	protected void CreateHeaderRow(Widget parent, string text)
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();

		Widget row = workspace.CreateWidget(WidgetType.OverlayWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, parent);
		if (!row)
			return;

		LayoutSlot.SetPadding(row, 0, 0, 0, 8);
		LayoutSlot.SetHorizontalAlign(row, LayoutHorizontalAlign.Stretch);

		Widget background = workspace.CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.IGNORE_CURSOR, UIColors.CONTRAST_DEFAULT, 0, row);
		if (background)
		{
			AlignableSlot.SetHorizontalAlign(background, LayoutHorizontalAlign.Stretch);
			AlignableSlot.SetVerticalAlign(background, LayoutVerticalAlign.Stretch);
		}

		TextWidget label = TextWidget.Cast(workspace.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, UIColors.NEUTRAL_INFORMATION, 2, row));
		if (!label)
			return;

		label.SetFont(REGULAR_FONT);
		label.SetExactFontSize(24);
		label.SetText(text);
		AlignableSlot.SetPadding(label, 16, 10, 12, 10);
	}

	//------------------------------------------------------------------------------------------------
	//! Orange sub header (like "Entity properties" in the vanilla editor)
	protected void CreateSubHeader(Widget parent, string text)
	{
		TextWidget label = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, UIColors.CONTRAST_COLOR, 0, parent));
		if (!label)
			return;

		label.SetFont(LABEL_FONT);
		label.SetExactFontSize(22);
		label.SetText(text);
		LayoutSlot.SetPadding(label, 0, 4, 0, 6);
	}

	//------------------------------------------------------------------------------------------------
	//! Colors from vanilla UIColors (layout only holds the structure)
	protected void ApplyVanillaStyle(Widget root)
	{
		Widget w = root.FindAnyWidget("PanelBackground");
		if (w)
			w.SetColor(Color.FromSRGBA(14, 18, 20, 225));

		w = root.FindAnyWidget("Background");
		if (w)
			w.SetColor(Color.FromSRGBA(0, 0, 0, 110));

		w = root.FindAnyWidget("TabBackground");
		if (w)
			w.SetColor(UIColors.CONTRAST_COLOR);

		w = root.FindAnyWidget("TabLine");
		if (w)
			w.SetColor(UIColors.CONTRAST_COLOR);

		w = root.FindAnyWidget("TabText");
		if (w)
			w.SetColor(Color.FromSRGBA(14, 18, 20, 255));

		w = root.FindAnyWidget("StatusBackground");
		if (w)
			w.SetColor(UIColors.BACKGROUND_DEFAULT);

		if (m_wTitle)
			m_wTitle.SetColor(UIColors.NEUTRAL_INFORMATION);

		TextWidget hint = TextWidget.Cast(root.FindAnyWidget("Hint"));
		if (hint)
			hint.SetColor(UIColors.IDLE_DISABLED);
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
