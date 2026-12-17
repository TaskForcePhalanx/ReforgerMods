//------------------------------------------------------------------------------------------------
//! Morphine in the TFP revive system: it lowers the heart rate of a downed patient, and too many doses
//! (or a dose with very low blood) cause a cardiac arrest. The healing over time of vanilla morphine moved
//! to the Painkillers item (TFP_ConsumablePainkillers), unless m_bMorphineHeals is set.
modded class SCR_ConsumableMorphine : SCR_ConsumableEffectHealthItems
{
	//------------------------------------------------------------------------------------------------
	//! Painkillers override this: they are the item that heals over time
	bool TFP_IsPainkiller()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool TFP_HealsOverTime()
	{
		return TFP_IsPainkiller() || TFP_ReviveSettings.Get().m_bMorphineHeals;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanApplyEffect(notnull IEntity target, notnull IEntity user, out SCR_EConsumableFailReason failReason)
	{
		if (TFP_HealsOverTime())
			return super.CanApplyEffect(target, user, failReason);

		// Morphine without healing: works on any living character
		return ChimeraCharacter.Cast(target) != null;
	}

	//------------------------------------------------------------------------------------------------
	override void ApplyEffect(notnull IEntity target, notnull IEntity user, IEntity item, ItemUseParameters animParams)
	{
		if (TFP_HealsOverTime())
		{
			super.ApplyEffect(target, user, item, animParams);
		}
		else if (item)
		{
			// Same as vanilla, but without the healing damage effects
			InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			if (itemComp)
				itemComp.RequestUserLock(user, false);
		}

		if (TFP_IsPainkiller())
			return;

		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(ChimeraCharacter.Cast(target));
		if (!damageManager)
			return;

		damageManager.TFP_OnMorphine(GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(user));
	}
}
