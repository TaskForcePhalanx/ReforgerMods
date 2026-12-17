//------------------------------------------------------------------------------------------------
//! Morphine in the TFP revive system: besides the vanilla healing over time it lowers the heart rate
//! of a downed patient, and too many doses (or a dose with very low blood) cause a cardiac arrest.
modded class SCR_ConsumableMorphine : SCR_ConsumableEffectHealthItems
{
	//------------------------------------------------------------------------------------------------
	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		super.ApplyEffect(target, user, item, animParams);

		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(ChimeraCharacter.Cast(target));
		if (!damageManager)
			return;

		damageManager.TFP_OnMorphine(GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user));
	}
}
