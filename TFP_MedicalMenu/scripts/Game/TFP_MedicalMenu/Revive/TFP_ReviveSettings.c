//------------------------------------------------------------------------------------------------
//! Down system values that can differ between players and AI
[BaseContainerProps()]
class TFP_ReviveGroupSettings
{
	[Attribute("1", desc: "Enable the down system for this group. Off = vanilla death rules.")]
	bool m_bEnabled;

	[Attribute("300", desc: "Seconds a downed character survives without being revived. 0 = unlimited", params: "0 3600")]
	float m_fBleedOutTime;

	[Attribute("2", desc: "Instant death if a single hit to the head deals at least this multiple of the head's max health (after armor). 0 = never", params: "0 100")]
	float m_fHeadshotInstakillFactor;

	[Attribute("5", desc: "Instant death if a single hit to any body part deals at least this multiple of its max health (after armor), e.g. explosions. 0 = never", params: "0 100")]
	float m_fOverkillFactor;

	//------------------------------------------------------------------------------------------------
	static TFP_ReviveGroupSettings Create(bool enabled, float bleedOutTime, float headshotFactor, float overkillFactor)
	{
		TFP_ReviveGroupSettings s = new TFP_ReviveGroupSettings();
		s.m_bEnabled = enabled;
		s.m_fBleedOutTime = bleedOutTime;
		s.m_fHeadshotInstakillFactor = headshotFactor;
		s.m_fOverkillFactor = overkillFactor;
		return s;
	}
}

//------------------------------------------------------------------------------------------------
//! Settings of the TFP down / revive system.
//! Priority: mission header (SCR_MissionHeader, "TFP Revive" section) > Configs/TFP_Revive/TFP_ReviveSettings.conf > defaults.
//! Only the server reads these values.
[BaseContainerProps(configRoot: true)]
class TFP_ReviveSettings
{
	protected static const ResourceName CONFIG = "{E88452E2E5C0FF0B}Configs/TFP_Revive/TFP_ReviveSettings.conf";

	[Attribute(desc: "Players. Default: enabled, 5 min, headshot 3x, overkill 5x")]
	ref TFP_ReviveGroupSettings m_Players;

	[Attribute(desc: "AI characters. Default: disabled")]
	ref TFP_ReviveGroupSettings m_AI;

	[Attribute("1", desc: "A downed character can only be revived when no body part is bleeding anymore")]
	bool m_bReviveRequiresNoBleeding;

	[Attribute("10", desc: "Seconds a medic needs to revive a downed character", params: "0 120")]
	float m_fReviveDuration;

	[Attribute("3", desc: "Max distance in meters between medic and patient during revive", params: "1 10")]
	float m_fReviveMaxDistance;

	[Attribute("0.3", desc: "Health (0..1) the character has at least after being revived", params: "0.01 1")]
	float m_fReviveHealthScaled;

	protected static ref TFP_ReviveSettings s_FileSettings;

	//------------------------------------------------------------------------------------------------
	static TFP_ReviveSettings Get()
	{
		SCR_MissionHeader header = SCR_MissionHeader.Cast(GetGame().GetMissionHeader());
		if (header)
		{
			TFP_ReviveSettings fromHeader = header.TFP_GetReviveSettings();
			if (fromHeader)
				return fromHeader.Complete();
		}

		if (!s_FileSettings)
		{
			Resource resource = Resource.Load(CONFIG);
			if (resource && resource.IsValid())
				s_FileSettings = TFP_ReviveSettings.Cast(BaseContainerTools.CreateInstanceFromContainer(resource.GetResource().ToBaseContainer()));

			if (!s_FileSettings)
			{
				Print("[TFP_Revive] Could not load " + CONFIG + ", using default settings", LogLevel.WARNING);
				s_FileSettings = new TFP_ReviveSettings();
				s_FileSettings.m_bReviveRequiresNoBleeding = true;
				s_FileSettings.m_fReviveDuration = 10;
				s_FileSettings.m_fReviveMaxDistance = 3;
				s_FileSettings.m_fReviveHealthScaled = 0.3;
			}

			s_FileSettings.Complete();
		}

		return s_FileSettings;
	}

	//------------------------------------------------------------------------------------------------
	//! Fill groups that are missing (e.g. not set up in the mission header) with defaults
	protected TFP_ReviveSettings Complete()
	{
		if (!m_Players)
			m_Players = TFP_ReviveGroupSettings.Create(true, 300, 3, 5);

		if (!m_AI)
			m_AI = TFP_ReviveGroupSettings.Create(false, 300, 2, 5);

		return this;
	}

	//------------------------------------------------------------------------------------------------
	//! Settings of the group the character belongs to (player or AI)
	static TFP_ReviveGroupSettings GetFor(IEntity character)
	{
		TFP_ReviveSettings settings = Get();
		if (EntityUtils.IsPlayer(character))
			return settings.m_Players;

		return settings.m_AI;
	}
}

//------------------------------------------------------------------------------------------------
//! Mission makers can set all down system values in the mission header (World Editor: mission header .conf)
modded class SCR_MissionHeader : MissionHeader
{
	[Attribute(desc: "TFP Revive: down / revive system settings. Leave empty to use Configs/TFP_Revive/TFP_ReviveSettings.conf")]
	protected ref TFP_ReviveSettings m_TFP_ReviveSettings;

	//------------------------------------------------------------------------------------------------
	TFP_ReviveSettings TFP_GetReviveSettings()
	{
		return m_TFP_ReviveSettings;
	}
}
