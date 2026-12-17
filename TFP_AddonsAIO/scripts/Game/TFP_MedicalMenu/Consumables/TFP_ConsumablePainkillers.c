//------------------------------------------------------------------------------------------------
//! Painkillers (item prefab Prefabs/Items/Medicine/TFP_Painkillers.et): the healing over time that vanilla
//! morphine has, without the pulse and overdose effect of morphine in the TFP revive system.
//! Reports the vanilla MORPHINE consumable type, so the vanilla injector action of the character
//! and our medical menu can use it.
[BaseContainerProps()]
class TFP_ConsumablePainkillers : SCR_ConsumableMorphine
{
	//------------------------------------------------------------------------------------------------
	override bool TFP_IsPainkiller()
	{
		return true;
	}
}
