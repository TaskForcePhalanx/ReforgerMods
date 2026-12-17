//------------------------------------------------------------------------------------------------
//! TFP down system: tell the local player that they are down and how to give up
modded class SCR_CharacterControllerComponent : CharacterControllerComponent
{
	//------------------------------------------------------------------------------------------------
	override void OnLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState, bool isJIP)
	{
		super.OnLifeStateChanged(previousLifeState, newLifeState, isJIP);

		if (newLifeState != ECharacterLifeState.INCAPACITATED || previousLifeState == newLifeState || isJIP)
			return;

		if (GetOwner() != SCR_PlayerController.GetLocalControlledEntity())
			return;

		// The downed flag may arrive a moment after the life state, so check a bit later
		GetGame().GetCallqueue().CallLater(TFP_ShowDownedHint, 500);
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_ShowDownedHint()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(GetOwner());
		if (!character)
			return;

		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damageManager || !damageManager.TFP_IsDowned())
			return;

		string text = "You are down and need a medic.";
		float remaining = damageManager.TFP_GetBleedOutRemaining();
		if (remaining > 0)
			text += " You die in " + TFP_ReviveUtils.FormatTime(remaining) + " if nobody revives you.";

		text += " To give up, use Respawn in the pause menu.";
		SCR_HintManagerComponent.ShowCustomHint(text, "Down", 15);
	}
}
