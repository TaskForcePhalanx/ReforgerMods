//------------------------------------------------------------------------------------------------
//! Expose the consumable type of vanilla healing actions, so the medical menu can pick
//! the right action (bandage, tourniquet, saline, morphine, ...) for a selected item.
modded class SCR_HealingUserAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	SCR_EConsumableType TFP_GetConsumableType()
	{
		return m_eConsumableType;
	}
}
