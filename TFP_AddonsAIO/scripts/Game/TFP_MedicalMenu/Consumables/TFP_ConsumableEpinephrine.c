//------------------------------------------------------------------------------------------------
//! Epinephrine auto injector (item prefab Prefabs/Items/Medicine/TFP_EpinephrineInjection.et).
//! Only usable on a downed patient in cardiac arrest, raises the CPR success chance for a while.
//! It reports the vanilla MORPHINE consumable type, so the existing vanilla injector user action of the
//! character (and our medical menu) can use it, without changing the character prefab.
[BaseContainerProps()]
class TFP_ConsumableEpinephrine : SCR_ConsumableEffectHealthItems
{
	//------------------------------------------------------------------------------------------------
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(ChimeraCharacter.Cast(target));
		if (!damageManager)
			return false;

		string reason;
		if (damageManager.TFP_CanGiveEpinephrine(reason))
			return true;

		if (damageManager.TFP_IsEpinephrineActive())
			failReason = SCR_EConsumableFailReason.ALREADY_APPLIED;
		else
			failReason = SCR_EConsumableFailReason.NOT_APPLICABLE;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanApplyEffectToHZ(notnull IEntity target, notnull IEntity user, ECharacterHitZoneGroup group, out SCR_EConsumableFailReason failReason = SCR_EConsumableFailReason.NONE)
	{
		return CanApplyEffect(target, user, failReason);
	}

	//------------------------------------------------------------------------------------------------
	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		super.ApplyEffect(target, user, item, animParams);

		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(ChimeraCharacter.Cast(target));
		if (!damageManager)
			return;

		damageManager.TFP_OnEpinephrine(GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user));
	}

	//------------------------------------------------------------------------------------------------
	override ItemUseParameters GetAnimationParameters(IEntity item, notnull IEntity target, ECharacterHitZoneGroup group = ECharacterHitZoneGroup.VIRTUAL)
	{
		ItemUseParameters itemUseParams = super.GetAnimationParameters(item, target, group);
		if (itemUseParams)
			itemUseParams.SetAllowMovementDuringAction(true);

		return itemUseParams;
	}

	//------------------------------------------------------------------------------------------------
	void TFP_ConsumableEpinephrine()
	{
		m_eConsumableType = SCR_EConsumableType.MORPHINE;
	}
}
