//------------------------------------------------------------------------------------------------
//! Small helpers for the TFP down / revive system
class TFP_ReviveUtils
{
	//------------------------------------------------------------------------------------------------
	//! 125 -> "2:05"
	static string FormatTime(float seconds)
	{
		int total = Math.Max(Math.Ceil(seconds), 0);
		int minutes = total / 60;
		int rest = total % 60;

		string restText = rest.ToString();
		if (rest < 10)
			restText = "0" + restText;

		return minutes.ToString() + ":" + restText;
	}

	//------------------------------------------------------------------------------------------------
	static SCR_CharacterDamageManagerComponent GetDamageManager(IEntity character)
	{
		SCR_ChimeraCharacter chimera = SCR_ChimeraCharacter.Cast(character);
		if (!chimera)
			return null;

		return SCR_CharacterDamageManagerComponent.Cast(chimera.GetDamageManager());
	}

	//------------------------------------------------------------------------------------------------
	static bool IsDowned(IEntity character)
	{
		SCR_CharacterDamageManagerComponent damageManager = GetDamageManager(character);
		return damageManager && damageManager.TFP_IsDowned();
	}
}
