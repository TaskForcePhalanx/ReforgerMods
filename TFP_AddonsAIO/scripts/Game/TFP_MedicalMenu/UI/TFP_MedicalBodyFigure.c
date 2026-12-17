//------------------------------------------------------------------------------------------------
//! Click handler of the whole figure. The part under the cursor is found by TFP_MedicalBodyFigure.
class TFP_BodyFigureHandler : ScriptedWidgetEventHandler
{
	TFP_MedicalBodyFigure m_Figure;

	//------------------------------------------------------------------------------------------------
	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (button == 0 && m_Figure)
			m_Figure.OnFigureClicked(x, y);

		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! One body part of the figure
class TFP_BodyPartShape
{
	ECharacterHitZoneGroup m_eGroup;
	ref array<float> m_aOutline;	//!< x0, y0, x1, y1, ... in figure coordinates
	ref array<int> m_aTriangles;	//!< indices into the outline points
	float m_fCenterX;
	float m_fCenterY;
	int m_iFillColor;
	ImageWidget m_wBleedingIcon;
	ImageWidget m_wTourniquetIcon;
}

//------------------------------------------------------------------------------------------------
//! Front view of the patient (ACE3 style). The patient faces the viewer,
//! so the patient's RIGHT side is on the LEFT of the screen.
//!
//! The figure is drawn with a CanvasWidget from vector shapes (no textures, nothing to import):
//! every body part is a filled polygon colored by its health (green -> red) with an outline
//! (dark, grey on hover, white when selected). A blood drop icon shows when the part is bleeding
//! and a tourniquet icon when a tourniquet is applied.
//! The shapes are generated from a drawing by tools/TFP_MedicalMenu/generate_body_figure.py
//! (see TFP_MedicalBodyFigureShapes.c).
class TFP_MedicalBodyFigure
{
	protected static const ResourceName MEDICAL_ICONS = "{B9199157B90D6216}UI/Textures/InventoryIcons/Medical/Medical-icons.imageset";
	protected static const string ICON_BLEEDING = "Blood_UI";
	protected static const string ICON_TOURNIQUET = "Tourniquet_UI";
	protected static const ResourceName LABEL_FONT = "{EABA4FE9D014CCEF}UI/Fonts/RobotoCondensed/RobotoCondensed_Bold.fnt";

	//! Size of the whole figure in pixels (reference resolution 1920x1080)
	static const float WIDTH = 300;
	static const float HEIGHT = 470;

	protected static const float ICON_SIZE = 24;
	protected static const float OUTLINE_WIDTH = 2;
	protected static const float OUTLINE_WIDTH_SELECTED = 3;

	protected Widget m_wRoot;
	protected CanvasWidget m_wCanvas;
	protected TFP_MedicalMenu m_Menu;
	protected ref TFP_BodyFigureHandler m_Handler;
	protected ref array<ref TFP_BodyPartShape> m_aParts = {};
	protected ref array<ref CanvasWidgetCommand> m_aCommands = {};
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

		m_wCanvas = CanvasWidget.Cast(workspace.CreateWidget(WidgetType.CanvasWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.IGNORE_CURSOR, Color.FromInt(Color.WHITE), 1, m_wRoot));
		if (m_wCanvas)
		{
			FrameSlot.SetAnchorMin(m_wCanvas, 0, 0);
			FrameSlot.SetAnchorMax(m_wCanvas, 1, 1);
			FrameSlot.SetOffsets(m_wCanvas, 0, 0, 0, 0);
		}
		else
		{
			Print("[TFP_MedicalMenu] Could not create the canvas widget of the body figure", LogLevel.ERROR);
		}

		CreatePart(ECharacterHitZoneGroup.UPPERTORSO);
		CreatePart(ECharacterHitZoneGroup.LOWERTORSO);
		CreatePart(ECharacterHitZoneGroup.HEAD);
		CreatePart(ECharacterHitZoneGroup.RIGHTARM);
		CreatePart(ECharacterHitZoneGroup.LEFTARM);
		CreatePart(ECharacterHitZoneGroup.RIGHTLEG);
		CreatePart(ECharacterHitZoneGroup.LEFTLEG);

		// Transparent button over the whole figure that receives the clicks
		Widget button = workspace.CreateWidget(WidgetType.ButtonWidgetTypeID, WidgetFlags.VISIBLE, Color.FromRGBA(255, 255, 255, 0), 10, m_wRoot);
		FrameSlot.SetAnchorMin(button, 0, 0);
		FrameSlot.SetAnchorMax(button, 1, 1);
		FrameSlot.SetOffsets(button, 0, 0, 0, 0);

		m_Handler = new TFP_BodyFigureHandler();
		m_Handler.m_Figure = this;
		button.AddHandler(m_Handler);

		// Side markers, the patient is shown from the front
		CreateSideLabel("R", 0);
		CreateSideLabel("L", WIDTH - 24);

		Redraw();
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

		foreach (TFP_BodyPartShape part : m_aParts)
		{
			part.m_iFillColor = GetHealthColor(damageMan.GetGroupHealthScaled(part.m_eGroup));
			part.m_wBleedingIcon.SetVisible(TFP_MedicalMenuUtils.IsBleeding(damageMan, part.m_eGroup));
			part.m_wTourniquetIcon.SetVisible(damageMan.GetGroupTourniquetted(part.m_eGroup));
		}

		Redraw();
	}

	//------------------------------------------------------------------------------------------------
	//! Follows the cursor for the hover outline. Call every frame.
	void UpdateHover()
	{
		int mouseX, mouseY;
		WidgetManager.GetMousePos(mouseX, mouseY);

		ECharacterHitZoneGroup group;
		bool hasHover = FindPartAt(mouseX, mouseY, group);

		if (hasHover == m_bHasHover && (!hasHover || group == m_eHovered))
			return;

		m_bHasHover = hasHover;
		if (hasHover)
			m_eHovered = group;

		Redraw();
	}

	//------------------------------------------------------------------------------------------------
	void OnFigureClicked(int x, int y)
	{
		ECharacterHitZoneGroup group;
		if (m_Menu && FindPartAt(x, y, group))
			m_Menu.SelectBodyPart(group);
	}

	//------------------------------------------------------------------------------------------------
	//! Body part at a screen position (pixels)
	protected bool FindPartAt(int screenX, int screenY, out ECharacterHitZoneGroup group)
	{
		if (!m_wRoot)
			return false;

		float rootX, rootY;
		m_wRoot.GetScreenPos(rootX, rootY);

		WorkspaceWidget workspace = GetGame().GetWorkspace();
		float x = workspace.DPIUnscale(screenX - rootX);
		float y = workspace.DPIUnscale(screenY - rootY);

		if (x < 0 || y < 0 || x > WIDTH || y > HEIGHT)
			return false;

		foreach (TFP_BodyPartShape part : m_aParts)
		{
			if (IsInsidePolygon(part.m_aOutline, x, y))
			{
				group = part.m_eGroup;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Even-odd test, polygon is x0, y0, x1, y1, ...
	protected static bool IsInsidePolygon(array<float> polygon, float x, float y)
	{
		bool inside = false;
		int count = polygon.Count() / 2;
		int j = count - 1;

		for (int i = 0; i < count; i++)
		{
			float xi = polygon[i * 2];
			float yi = polygon[i * 2 + 1];
			float xj = polygon[j * 2];
			float yj = polygon[j * 2 + 1];

			if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
				inside = !inside;

			j = i;
		}

		return inside;
	}

	//------------------------------------------------------------------------------------------------
	//! Rebuild the draw commands: all fills first, then the outlines (selected part last, so it is on top)
	protected void Redraw()
	{
		if (!m_wCanvas)
			return;

		// Canvas coordinates are physical pixels
		float scale = GetGame().GetWorkspace().DPIScale(1);

		m_aCommands = {};

		foreach (TFP_BodyPartShape part : m_aParts)
		{
			TriMeshDrawCommand fill = new TriMeshDrawCommand();
			fill.m_iColor = part.m_iFillColor;
			fill.m_Vertices = ScaleVertices(part.m_aOutline, scale);
			fill.m_Indices = part.m_aTriangles;
			m_aCommands.Insert(fill);
		}

		foreach (TFP_BodyPartShape part : m_aParts)
		{
			if (part.m_eGroup != m_eSelected)
				m_aCommands.Insert(CreateOutline(part, scale, false));
		}

		foreach (TFP_BodyPartShape part : m_aParts)
		{
			if (part.m_eGroup == m_eSelected)
				m_aCommands.Insert(CreateOutline(part, scale, true));
		}

		m_wCanvas.SetDrawCommands(m_aCommands);
	}

	//------------------------------------------------------------------------------------------------
	protected LineDrawCommand CreateOutline(TFP_BodyPartShape part, float scale, bool selected)
	{
		LineDrawCommand line = new LineDrawCommand();
		line.m_Vertices = ScaleVertices(part.m_aOutline, scale);
		line.m_bShouldEnclose = true;

		if (selected)
		{
			line.m_iColor = Color.FromRGBA(255, 255, 255, 255).PackToInt();
			line.m_fWidth = OUTLINE_WIDTH_SELECTED * scale;
		}
		else if (m_bHasHover && part.m_eGroup == m_eHovered)
		{
			line.m_iColor = Color.FromRGBA(190, 190, 190, 255).PackToInt();
			line.m_fWidth = OUTLINE_WIDTH_SELECTED * scale;
		}
		else
		{
			line.m_iColor = Color.FromRGBA(25, 25, 25, 255).PackToInt();
			line.m_fWidth = OUTLINE_WIDTH * scale;
		}

		return line;
	}

	//------------------------------------------------------------------------------------------------
	protected static array<float> ScaleVertices(array<float> vertices, float scale)
	{
		array<float> result = {};
		foreach (float value : vertices)
		{
			result.Insert(value * scale);
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! 100% = green, 50% = yellow, 0% = red
	protected static int GetHealthColor(float health)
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

		return Color.FromRGBA(r, g, 40, 255).PackToInt();
	}

	//------------------------------------------------------------------------------------------------
	protected void CreatePart(ECharacterHitZoneGroup group)
	{
		TFP_BodyPartShape part = new TFP_BodyPartShape();
		part.m_eGroup = group;
		part.m_iFillColor = GetHealthColor(1);

		if (!TFP_MedicalBodyFigureShapes.Get(group, part.m_aOutline, part.m_aTriangles, part.m_fCenterX, part.m_fCenterY))
		{
			Print("[TFP_MedicalMenu] No shape for body part " + typename.EnumToString(ECharacterHitZoneGroup, group), LogLevel.ERROR);
			return;
		}

		part.m_wBleedingIcon = CreateIcon(ICON_BLEEDING, Color.FromRGBA(200, 0, 0, 255), part.m_fCenterX, part.m_fCenterY, 5);
		part.m_wTourniquetIcon = CreateIcon(ICON_TOURNIQUET, Color.FromRGBA(20, 20, 20, 255), part.m_fCenterX, part.m_fCenterY - ICON_SIZE - 4, 6);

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
	//! Icon from the vanilla medical imageset, centered on (x, y) of the figure
	protected ImageWidget CreateIcon(string iconName, Color color, float x, float y, int sort)
	{
		ImageWidget icon = ImageWidget.Cast(GetGame().GetWorkspace().CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.IGNORE_CURSOR, color, sort, m_wRoot));
		icon.LoadImageFromSet(0, MEDICAL_ICONS, iconName);
		FrameSlot.SetAnchorMin(icon, 0, 0);
		FrameSlot.SetAnchorMax(icon, 0, 0);
		FrameSlot.SetAlignment(icon, 0.5, 0.5);
		FrameSlot.SetPos(icon, x, y);
		FrameSlot.SetSize(icon, ICON_SIZE, ICON_SIZE);
		icon.SetVisible(false);
		return icon;
	}
}
