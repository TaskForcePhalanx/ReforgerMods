//------------------------------------------------------------------------------------------------
//! Settings of the TFP down / revive system.
//! Values are read from Configs/TFP_Revive/TFP_ReviveSettings.conf. If that file cannot be loaded,
//! the defaults below are used (they match the .conf).
[BaseContainerProps(configRoot: true)]
class TFP_ReviveSettings
{
	protected static const ResourceName CONFIG = "{E88452E2E5C0FF0B}Configs/TFP_Revive/TFP_ReviveSettings.conf";

	[Attribute("1", desc: "Enable the down system. If disabled, vanilla death rules apply.")]
	bool m_bEnabled = true;

	[Attribute("0", desc: "Also apply the down system to AI characters (otherwise only players)")]
	bool m_bAffectAI = false;

	[Attribute("300", desc: "Seconds a downed character survives without being revived. 0 = unlimited", params: "0 3600")]
	float m_fBleedOutTime = 300;

	[Attribute("2", desc: "Instant death if a single hit to the head deals at least this multiple of the head's max health (after armor). 0 = never", params: "0 100")]
	float m_fHeadshotInstakillFactor = 2;

	[Attribute("5", desc: "Instant death if a single hit to any body part deals at least this multiple of its max health (after armor), e.g. explosions. 0 = never", params: "0 100")]
	float m_fOverkillFactor = 5;

	[Attribute("1", desc: "A downed character can only be revived when no body part is bleeding anymore")]
	bool m_bReviveRequiresNoBleeding = true;

	[Attribute("10", desc: "Seconds a medic needs to revive a downed character", params: "0 120")]
	float m_fReviveDuration = 10;

	[Attribute("3", desc: "Max distance in meters between medic and patient during revive", params: "1 10")]
	float m_fReviveMaxDistance = 3;

	[Attribute("0.3", desc: "Health (0..1) the character has at least after being revived", params: "0.01 1")]
	float m_fReviveHealthScaled = 0.3;

	protected static ref TFP_ReviveSettings s_Instance;

	//------------------------------------------------------------------------------------------------
	static TFP_ReviveSettings Get()
	{
		if (s_Instance)
			return s_Instance;

		Resource resource = Resource.Load(CONFIG);
		if (resource && resource.IsValid())
			s_Instance = TFP_ReviveSettings.Cast(BaseContainerTools.CreateInstanceFromContainer(resource.GetResource().ToBaseContainer()));

		if (!s_Instance)
		{
			Print("[TFP_Revive] Could not load " + CONFIG + ", using default settings", LogLevel.WARNING);
			s_Instance = new TFP_ReviveSettings();
		}

		return s_Instance;
	}
}
