//------------------------------------------------------------------------------------------------
//! The vanilla "Inspect casualty" action exists on every character and is already shown
//! when the character is wounded. Instead of only showing the info widget, it now opens
//! the medical menu, which allows treating the casualty directly from the inventory.
modded class SCR_InspectCasualtyUserAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		// Local-only action (HasLocalEffectOnly), so this runs on the client of the user
		SCR_ChimeraCharacter target = SCR_ChimeraCharacter.Cast(pOwnerEntity);
		if (!target || pUserEntity != SCR_PlayerController.GetLocalControlledEntity())
		{
			super.PerformAction(pOwnerEntity, pUserEntity);
			return;
		}

		TFP_MedicalMenu.OpenFor(target);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		outName = TFP_MedicalMenuUtils.ACTION_NAME;
		return true;
	}
}
