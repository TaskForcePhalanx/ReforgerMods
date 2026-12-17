//------------------------------------------------------------------------------------------------
//! TFP down system: the health hit zone never drops to 0 while death is prevented.
//! The damage that would destroy it is reduced so 1 HP remains, and the character goes down instead.
//! See SCR_CharacterDamageManagerComponent.c (TFP_Revive) for the full rules.
modded class SCR_CharacterHealthHitZone : SCR_HitZone
{
	//------------------------------------------------------------------------------------------------
	override float ComputeEffectiveDamage(notnull BaseDamageContext damageContext, bool isDOT)
	{
		float damage = super.ComputeEffectiveDamage(damageContext, isDOT);
		if (damage <= 0)
			return damage;

		float health = GetHealth();
		if (damage < health)
			return damage;

		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(GetHitZoneContainer());
		if (!damageManager || !damageManager.TFP_IsDeathPrevented())
			return damage;

		damageManager.TFP_ScheduleGoDown();
		return Math.Max(health - 1, 0);
	}
}
