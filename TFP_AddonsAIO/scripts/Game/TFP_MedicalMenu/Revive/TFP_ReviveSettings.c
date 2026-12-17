//------------------------------------------------------------------------------------------------
//! Down system values that can differ between players and AI
[BaseContainerProps()]
class TFP_ReviveGroupSettings
{
	[Attribute("1", desc: "Enable the down system for this group. Off = vanilla death rules.")]
	bool m_bEnabled;

	[Attribute("2", desc: "Instant death if a single hit to the head deals at least this multiple of the head's max health (after armor). 0 = never", params: "0 100")]
	float m_fHeadshotInstakillFactor;

	[Attribute("5", desc: "Instant death if a single hit to any body part deals at least this multiple of its max health (after armor), e.g. explosions. 0 = never", params: "0 100")]
	float m_fOverkillFactor;

	//------------------------------------------------------------------------------------------------
	static TFP_ReviveGroupSettings Create(bool enabled, float headshotFactor, float overkillFactor)
	{
		TFP_ReviveGroupSettings s = new TFP_ReviveGroupSettings();
		s.m_bEnabled = enabled;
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

	[Attribute("0", desc: "Seconds the slap (wake-up) takes. 0 = instant", params: "0 120")]
	float m_fReviveDuration;

	[Attribute("3", desc: "Max distance in meters between medic and patient during revive", params: "1 10")]
	float m_fReviveMaxDistance;

	[Attribute("0.3", desc: "Health (0..1) the character has at least after being revived", params: "0.01 1")]
	float m_fReviveHealthScaled;

	[Attribute("0.5", desc: "Blood level (0..1) a downed character needs to be revived. Vanilla knocks out at ~0.33 (prefab value), so this must be higher to matter", params: "0 1")]
	float m_fReviveMinBloodScaled;

	[Attribute("0.5", desc: "Below this blood level (0..1) the heart stops (no pulse). Restoring blood above it brings the pulse back", params: "0 1")]
	float m_fCardiacArrestBloodScaled;

	[Attribute("180", desc: "Seconds a character can stay without pulse before dying. Blood has to be restored (saline) before that", params: "1 600")]
	float m_fCardiacArrestTimeout;

	[Attribute("15", desc: "Seconds per CPR cycle. After each cycle there is a chance the heart restarts", params: "1 120")]
	float m_fCPRCycleSeconds;

	[Attribute("0.3", desc: "Chance (0..1) per CPR cycle that the heart restarts. Needs blood above the cardiac arrest level", params: "0 1")]
	float m_fCPRSuccessChance;

	[Attribute("0", desc: "TEST ONLY: every character that goes down starts in cardiac arrest (no pulse), so CPR can be tested without waiting for blood loss")]
	bool m_bTestStartInCardiacArrest;

	[Attribute("1", desc: "Play the CPR animation (medic kneels next to the patient). If it does not work in your setup, switch it off: CPR itself works without")]
	bool m_bCPRAnimation;

	[Attribute("0.8", desc: "A downed patient with a pulse can wake up on his own when blood is at or above this level (0..1)", params: "0 1")]
	float m_fAutoWakeBloodScaled;

	[Attribute("10", desc: "Seconds between two chances to wake up on his own", params: "1 600")]
	float m_fAutoWakeIntervalSeconds;

	[Attribute("0.1", desc: "Chance (0..1) per interval to wake up on his own. 0 = never", params: "0 1")]
	float m_fAutoWakeChance;

	[Attribute("0", desc: "Morphine also heals over time like vanilla. Off: only the Painkillers item heals, morphine only affects the pulse (and overdose)")]
	bool m_bMorphineHeals;

	[Attribute("15", desc: "Morphine: heart rate reduction in bpm while it is active (downed patients)", params: "0 60")]
	float m_fMorphinePulseReduction;

	[Attribute("300", desc: "Morphine: seconds it stays active. Doses given within this time add up for the overdose check", params: "1 3600")]
	float m_fMorphineDuration;

	[Attribute("3", desc: "Morphine: this many active doses at once cause an overdose (cardiac arrest). 0 = no overdose", params: "0 20")]
	int m_iMorphineOverdoseDoses;

	[Attribute("0.3", desc: "Morphine: below this blood level (0..1) every dose carries an overdose risk", params: "0 1")]
	float m_fMorphineLowBloodScaled;

	[Attribute("0.5", desc: "Morphine: chance (0..1) of cardiac arrest per dose while blood is below the low blood level", params: "0 1")]
	float m_fMorphineLowBloodArrestChance;

	[Attribute("0.4", desc: "Epinephrine: added to the CPR success chance while it is active", params: "0 1")]
	float m_fEpinephrineCPRBonus;

	[Attribute("180", desc: "Epinephrine: seconds it stays active", params: "1 3600")]
	float m_fEpinephrineDuration;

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
				s_FileSettings.m_fReviveDuration = 0;
				s_FileSettings.m_fReviveMaxDistance = 3;
				s_FileSettings.m_fReviveHealthScaled = 0.3;
				s_FileSettings.m_fReviveMinBloodScaled = 0.5;
				s_FileSettings.m_fCardiacArrestBloodScaled = 0.5;
				s_FileSettings.m_fCardiacArrestTimeout = 180;
				s_FileSettings.m_fCPRCycleSeconds = 15;
				s_FileSettings.m_fCPRSuccessChance = 0.3;
				s_FileSettings.m_bCPRAnimation = true;
				s_FileSettings.m_fAutoWakeBloodScaled = 0.8;
				s_FileSettings.m_fAutoWakeIntervalSeconds = 10;
				s_FileSettings.m_fAutoWakeChance = 0.1;
				s_FileSettings.m_bMorphineHeals = false;
				s_FileSettings.m_fMorphinePulseReduction = 15;
				s_FileSettings.m_fMorphineDuration = 300;
				s_FileSettings.m_iMorphineOverdoseDoses = 3;
				s_FileSettings.m_fMorphineLowBloodScaled = 0.3;
				s_FileSettings.m_fMorphineLowBloodArrestChance = 0.5;
				s_FileSettings.m_fEpinephrineCPRBonus = 0.4;
				s_FileSettings.m_fEpinephrineDuration = 180;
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
			m_Players = TFP_ReviveGroupSettings.Create(true, 3, 5);

		if (!m_AI)
			m_AI = TFP_ReviveGroupSettings.Create(false, 2, 5);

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
