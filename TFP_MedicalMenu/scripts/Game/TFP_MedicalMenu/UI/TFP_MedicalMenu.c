//------------------------------------------------------------------------------------------------
//! Medical menu (ACE3 style) for treating another character directly from the medic's inventory.
//!
//! Left column:  body parts of the patient with health / bleeding / tourniquet state
//! Right column: items from the medic's inventory that can be applied to the selected body part
//!
//! Opened via the vanilla "Inspect casualty" action (see SCR_InspectCasualtyUserAction.c)
class TFP_MedicalMenu : ChimeraMenuBase
{
	//! Vanilla text button, reused so no own button layout is needed
	protected static const ResourceName BUTTON_LAYOUT = "{D27D044A8145DC7C}UI/layouts/WidgetLibrary/Buttons/WLib_ButtonTextUnderlined.layout";

	//! Same font as the rest of the menu (widgets created from script have no font set otherwise)
	protected static const ResourceName LABEL_FONT = "{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt";

	//! How often the patient state is re-read (seconds)
	protected static const float REFRESH_INTERVAL = 0.5;

	protected static SCR_ChimeraCharacter s_PendingTarget;

	protected SCR_ChimeraCharacter m_User;
	protected SCR_ChimeraCharacter m_Target;
	protected ECharacterHitZoneGroup m_eSelectedGroup;

	protected TextWidget m_wTitle;
	protected TextWidget m_wPatientStatus;
	protected TextWidget m_wFeedback;
	protected Widget m_wBodyPartList;
	protected Widget m_wItemList;

	protected ref map<SCR_ButtonBaseComponent, ECharacterHitZoneGroup> m_mBodyPartButtons = new map<SCR_ButtonBaseComponent, ECharacterHitZoneGroup>();
	protected ref map<SCR_ButtonBaseComponent, IEntity> m_mItemButtons = new map<SCR_ButtonBaseComponent, IEntity>();
	protected SCR_ButtonBaseComponent m_RemoveTourniquetButton;

	protected float m_fRefreshTimer;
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
		m_wBodyPartList = root.FindAnyWidget("BodyPartList");
		m_wItemList = root.FindAnyWidget("ItemList");

		if (!m_User || !m_Target || !m_wBodyPartList || !m_wItemList)
		{
			Print("[TFP_MedicalMenu] Menu could not be initialized (user/target/layout missing)", LogLevel.ERROR);
			Close();
			return;
		}

		GetGame().GetInputManager().AddActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		GetGame().GetInputManager().AddActionListener("MenuOpen", EActionTrigger.DOWN, OnBack);
		TFP_MedicalTreatment.GetOnFeedback().Insert(OnTreatmentFeedback);

		m_eSelectedGroup = SelectDefaultGroup();
		SetFeedback("Select a body part, then click an item", true);
		Refresh(true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		super.OnMenuClose();

		GetGame().GetInputManager().RemoveActionListener("MenuBack", EActionTrigger.DOWN, OnBack);
		GetGame().GetInputManager().RemoveActionListener("MenuOpen", EActionTrigger.DOWN, OnBack);
		TFP_MedicalTreatment.GetOnFeedback().Remove(OnTreatmentFeedback);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);

		m_fRefreshTimer += tDelta;
		if (m_fRefreshTimer < REFRESH_INTERVAL)
			return;

		m_fRefreshTimer = 0;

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
	//! Start with the body part that bleeds the most, otherwise the first one
	protected ECharacterHitZoneGroup SelectDefaultGroup()
	{
		SCR_CharacterDamageManagerComponent damageMan = TFP_MedicalMenuUtils.GetDamageManager(m_Target);
		if (!damageMan)
			return ECharacterHitZoneGroup.HEAD;

		ECharacterHitZoneGroup best = ECharacterHitZoneGroup.HEAD;
		float bestDot;
		foreach (ECharacterHitZoneGroup group : TFP_MedicalMenuUtils.BODY_PARTS)
		{
			float dot = damageMan.GetGroupDamageOverTime(group, EDamageType.BLEEDING);
			if (dot > bestDot)
			{
				bestDot = dot;
				best = group;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Rebuild the lists, but only when something changed (keeps hover/focus stable)
	protected void Refresh(bool force)
	{
		SCR_CharacterDamageManagerComponent damageMan = TFP_MedicalMenuUtils.GetDamageManager(m_Target);
		if (!damageMan)
			return;

		if (m_wPatientStatus)
			m_wPatientStatus.SetText(TFP_MedicalMenuUtils.GetPatientSummary(m_Target));

		array<ref TFP_MedicalItemEntry> items = {};
		TFP_MedicalMenuUtils.FindApplicableItems(m_User, m_Target, m_eSelectedGroup, items);

		// Signature of everything that is shown in the lists
		string signature = m_eSelectedGroup.ToString();
		foreach (ECharacterHitZoneGroup group : TFP_MedicalMenuUtils.BODY_PARTS)
		{
			signature += "|" + TFP_MedicalMenuUtils.GetBodyPartLabel(damageMan, group);
		}

		foreach (TFP_MedicalItemEntry entry : items)
		{
			signature += "|" + entry.m_sName + entry.m_iCount.ToString();
		}

		if (!force && signature == m_sLastStateSignature)
			return;

		m_sLastStateSignature = signature;
		RebuildBodyParts(damageMan);
		RebuildItems(damageMan, items);
	}

	//------------------------------------------------------------------------------------------------
	protected void RebuildBodyParts(SCR_CharacterDamageManagerComponent damageMan)
	{
		ClearChildren(m_wBodyPartList);
		m_mBodyPartButtons.Clear();

		foreach (ECharacterHitZoneGroup group : TFP_MedicalMenuUtils.BODY_PARTS)
		{
			string label = TFP_MedicalMenuUtils.GetBodyPartLabel(damageMan, group);
			if (group == m_eSelectedGroup)
				label = "> " + label;

			SCR_ButtonBaseComponent button = CreateButton(m_wBodyPartList, label);
			if (!button)
				continue;

			button.m_OnClicked.Insert(OnBodyPartClicked);
			m_mBodyPartButtons.Insert(button, group);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RebuildItems(SCR_CharacterDamageManagerComponent damageMan, array<ref TFP_MedicalItemEntry> items)
	{
		ClearChildren(m_wItemList);
		m_mItemButtons.Clear();
		m_RemoveTourniquetButton = null;

		CreateLabel(m_wItemList, "Treat: " + TFP_MedicalMenuUtils.GetBodyPartName(m_eSelectedGroup));

		if (damageMan.GetGroupTourniquetted(m_eSelectedGroup))
		{
			m_RemoveTourniquetButton = CreateButton(m_wItemList, "Remove tourniquet");
			if (m_RemoveTourniquetButton)
				m_RemoveTourniquetButton.m_OnClicked.Insert(OnRemoveTourniquetClicked);
		}

		if (items.IsEmpty())
		{
			CreateLabel(m_wItemList, "No applicable items in inventory");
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
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBodyPartClicked(SCR_ButtonBaseComponent button)
	{
		ECharacterHitZoneGroup group;
		if (!m_mBodyPartButtons.Find(button, group))
			return;

		m_eSelectedGroup = group;
		// Rebuild on next frame, the clicked button gets destroyed otherwise while handling its own event
		GetGame().GetCallqueue().CallLater(Refresh, 0, false, true);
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
			m_wFeedback.SetColor(Color.FromRGBA(200, 230, 200, 255));
		else
			m_wFeedback.SetColor(Color.FromRGBA(255, 120, 100, 255));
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
