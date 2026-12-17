//------------------------------------------------------------------------------------------------
//! Treatment history: records every consumable that is applied to another character
//! (bandage, tourniquet, saline, morphine, ...), no matter if it was done through the
//! medical menu or the normal action wheel.
modded class SCR_ConsumableItemComponent : SCR_GadgetComponent
{
	override void ApplyItemEffect(IEntity target, IEntity user, ItemUseParameters animParams, IEntity item, bool deleteItem = true)
	{
		// The item may be deleted by the call below, so read everything first
		if (Replication.IsServer() && target && user && item && target != user)
		{
			string text = TFP_MedicalMenuUtils.GetItemName(item);
			if (animParams)
			{
				string part = TFP_MedicalHistory.BodyPartFromBandagingPart(animParams.GetIntParam());
				if (!part.IsEmpty())
					text += " (" + part + ")";
			}

			TFP_MedicalHistory.Add(target, TFP_MedicalHistory.GetActorName(user), text);
		}

		super.ApplyItemEffect(target, user, animParams, item, deleteItem);
	}
}
