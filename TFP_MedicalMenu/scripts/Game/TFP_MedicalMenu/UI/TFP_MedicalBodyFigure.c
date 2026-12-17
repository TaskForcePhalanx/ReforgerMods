//------------------------------------------------------------------------------------------------
//! Click / hover handler for one body part of the figure
class TFP_BodyPartHandler : ScriptedWidgetEventHandler
{
	TFP_MedicalBodyFigure m_Figure;
	ECharacterHitZoneGroup m_eGroup;

	//------------------------------------------------------------------------------------------------
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button == 0 && m_Figure)
			m_Figure.OnPartClicked(m_eGroup);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseEnter(Widget w, int x, int y)
	{
		if (m_Figure)
			m_Figure.OnPartHovered(m_eGroup, true);

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		if (m_Figure)
			m_Figure.OnPartHovered(m_eGroup, false);

		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! Widgets of one body part
class TFP_BodyPartWidgets
{
	ECharacterHitZoneGroup m_eGroup;
	Widget m_wRoot;
	ImageWidget m_wBorder;
	ImageWidget m_wFill;
	ImageWidget m_wBleedingIcon;
	ImageWidget m_wTourniquetIcon;
	ref TFP_BodyPartHandler m_Handler;
}

//------------------------------------------------------------------------------------------------
//! Schematic front view of the patient (ACE3 style). The patient faces the viewer,
//! so the patient's RIGHT side is on the LEFT of the screen.
//!
//! Every body part is a box colored by its health (green -> red), with a blood drop icon
//! when it is bleeding and a tourniquet icon when a tourniquet is applied.
//! All widgets are created from script, so no extra layout file is needed.
class TFP_MedicalBodyFigure
{
	protected static const ResourceName MEDICAL_ICONS = "{B9199157B90D6216}UI/Textures/InventoryIcons/Medical/Medical-icons.imageset";
	protected static const string ICON_BLEEDING = "Blood_UI";
	protected static const string ICON_TOURNIQUET = "Tourniquet_UI";
	protected static const ResourceName LABEL_FONT = "{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt";

	//! Size of the whole figure in pixels (reference resolution 1920x1080)
	static const float WIDTH = 300;
	static const float HEIGHT = 470;

	protected static const float BORDER = 3;

	protected Widget m_wRoot;
	protected TFP_MedicalMenu m_Menu;
	protected ref array<ref TFP_BodyPartWidgets> m_aParts = {};
	protected ECharacterHitZoneGroup m_eSelected;
	protected ECharacterHitZoneGroup m_eHovered;
	protected bool m_bHasHover;

	//------------------------------------------------------------------------------------------------
	void TFP_MedicalBodyFigure(notnull Widget parent, TFP_MedicalMenu menu)
	{
		m_Menu = menu;
		WorkspaceWidget workspace = GetGame().GetWorkspace();

		m_wRoot = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, parent);
		FrameSlot.SetAnchorMin(m_wRoot, 0, 0);
		FrameSlot.SetAnchorMax(m_wRoot, 0, 0);
		FrameSlot.SetPos(m_wRoot, 20, 10);
		FrameSlot.SetSize(m_wRoot, WIDTH, HEIGHT);

		//                 group                              x    y    w    h
		CreatePart(ECharacterHitZoneGroup.HEAD,              115,   0,  70,  70);
		CreatePart(ECharacterHitZoneGroup.UPPERTORSO,         90,  78, 120, 110);
		CreatePart(ECharacterHitZoneGroup.LOWERTORSO,         90, 192, 120,  70);
		CreatePart(ECharacterHitZoneGroup.RIGHTARM,           44,  78,  42, 190);
		CreatePart(ECharacterHitZoneGroup.LEFTARM,           214,  78,  42, 190);
		CreatePart(ECharacterHitZoneGroup.RIGHTLEG,           90, 266,  58, 200);
		CreatePart(ECharacterHitZoneGroup.LEFTLEG,           152, 266,  58, 200);

		// Side markers, the patient is shown from the front
		CreateSideLabel("R", 0);
		CreateSideLabel("L", WIDTH - 24);
	}

	//------------------------------------------------------------------------------------------------
	void SetSelected(ECharacterHitZoneGroup group)
	{
		m_eSelected = group;
	}

	//------------------------------------------------------------------------------------------------
	//! Re-color all parts from the patient's current state
	void Update(SCR_CharacterDamageManagerComponent damageMan)
	{
		if (!damageMan)
			return;

		foreach (TFP_BodyPartWidgets part : m_aParts)
		{
			float health = damageMan.GetGroupHealthScaled(part.m_eGroup);
			part.m_wFill.SetColor(GetHealthColor(health));

			part.m_wBleedingIcon.SetVisible(TFP_MedicalMenuUtils.IsBleeding(damageMan, part.m_eGroup));
			part.m_wTourniquetIcon.SetVisible(damageMan.GetGroupTourniquetted(part.m_eGroup));

			if (part.m_eGroup == m_eSelected)
				part.m_wBorder.SetColor(Color.FromRGBA(255, 255, 255, 255));
			else if (m_bHasHover && part.m_eGroup == m_eHovered)
				part.m_wBorder.SetColor(Color.FromRGBA(170, 170, 170, 255));
			else
				part.m_wBorder.SetColor(Color.FromRGBA(25, 25, 25, 255));
		}
	}

	//------------------------------------------------------------------------------------------------
	void OnPartClicked(ECharacterHitZoneGroup group)
	{
		if (m_Menu)
			m_Menu.SelectBodyPart(group);
	}

	//------------------------------------------------------------------------------------------------
	void OnPartHovered(ECharacterHitZoneGroup group, bool hovered)
	{
		if (hovered)
		{
			m_eHovered = group;
			m_bHasHover = true;
		}
		else if (m_eHovered == group)
		{
			m_bHasHover = false;
		}

		if (m_Menu)
			m_Menu.RefreshBodyFigure();
	}

	//------------------------------------------------------------------------------------------------
	//! 100% = green, 50% = yellow, 0% = red
	protected static Color GetHealthColor(float health)
	{
		health = Math.Clamp(health, 0, 1);

		int r, g;
		if (health >= 0.5)
		{
			float t = (health - 0.5) * 2; // 0..1
			r = Math.Lerp(220, 60, t);
			g = Math.Lerp(190, 160, t);
		}
		else
		{
			float t = health * 2; // 0..1
			r = Math.Lerp(190, 220, t);
			g = Math.Lerp(30, 190, t);
		}

		return Color.FromRGBA(r, g, 40, 255);
	}

	//------------------------------------------------------------------------------------------------
	protected void CreatePart(ECharacterHitZoneGroup group, float x, float y, float w, float h)
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();

		TFP_BodyPartWidgets part = new TFP_BodyPartWidgets();
		part.m_eGroup = group;

		// Container
		part.m_wRoot = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE, Color.FromInt(Color.WHITE), 0, m_wRoot);
		FrameSlot.SetAnchorMin(part.m_wRoot, 0, 0);
		FrameSlot.SetAnchorMax(part.m_wRoot, 0, 0);
		FrameSlot.SetPos(part.m_wRoot, x, y);
		FrameSlot.SetSize(part.m_wRoot, w, h);

		// Border (full size) and fill (inset by BORDER)
		part.m_wBorder = CreateImage(part.m_wRoot, Color.FromRGBA(25, 25, 25, 255), 1);
		StretchInParent(part.m_wBorder, 0);

		part.m_wFill = CreateImage(part.m_wRoot, Color.FromRGBA(60, 160, 40, 255), 2);
		StretchInParent(part.m_wFill, BORDER);

		// Icons, centered
		float iconSize = Math.Min(32, w - 10);
		part.m_wBleedingIcon = CreateIcon(part.m_wRoot, ICON_BLEEDING, Color.FromRGBA(200, 0, 0, 255), iconSize, 0, 4);
		part.m_wTourniquetIcon = CreateIcon(part.m_wRoot, ICON_TOURNIQUET, Color.FromRGBA(20, 20, 20, 255), iconSize, -iconSize - 4, 5);

		// Transparent button on top that receives the clicks
		Widget button = workspace.CreateWidget(WidgetType.ButtonWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(255, 255, 255, 0), 10, part.m_wRoot);
		StretchInParent(button, 0);

		part.m_Handler = new TFP_BodyPartHandler();
		part.m_Handler.m_Figure = this;
		part.m_Handler.m_eGroup = group;
		button.AddHandler(part.m_Handler);

		m_aParts.Insert(part);
	}

	//------------------------------------------------------------------------------------------------
	protected void CreateSideLabel(string text, float x)
	{
		TextWidget label = TextWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, Color.FromRGBA(200, 200, 200, 255), 0, m_wRoot));
		if (!label)
			return;

		FrameSlot.SetAnchorMin(label, 0, 0);
		FrameSlot.SetAnchorMax(label, 0, 0);
		FrameSlot.SetPos(label, x, 0);
		FrameSlot.SetSize(label, 24, 30);
		label.SetFont(LABEL_FONT);
		label.SetExactFontSize(26);
		label.SetText(text);
	}

	//------------------------------------------------------------------------------------------------
	protected ImageWidget CreateImage(Widget parent, Color color, int sort)
	{
		return ImageWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.IGNORE_CURSOR, color, sort, parent));
	}

	//------------------------------------------------------------------------------------------------
	//! Icon from the vanilla medical imageset, centered in the parent (+ vertical offset)
	protected ImageWidget CreateIcon(Widget parent, string iconName, Color color, float size, float offsetY, int sort)
	{
		ImageWidget icon = CreateImage(parent, color, sort);
		icon.LoadImageFromSet(0, MEDICAL_ICONS, iconName);
		FrameSlot.SetAnchorMin(icon, 0.5, 0.5);
		FrameSlot.SetAnchorMax(icon, 0.5, 0.5);
		FrameSlot.SetAlignment(icon, 0.5, 0.5);
		FrameSlot.SetPos(icon, 0, offsetY);
		FrameSlot.SetSize(icon, size, size);
		icon.SetVisible(false);
		return icon;
	}

	//------------------------------------------------------------------------------------------------
	protected static void StretchInParent(Widget w, float inset)
	{
		FrameSlot.SetAnchorMin(w, 0, 0);
		FrameSlot.SetAnchorMax(w, 1, 1);
		FrameSlot.SetOffsets(w, inset, inset, inset, inset);
	}
}
