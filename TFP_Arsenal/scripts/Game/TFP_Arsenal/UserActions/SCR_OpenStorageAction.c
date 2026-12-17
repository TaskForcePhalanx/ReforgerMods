//------------------------------------------------------------------------------------------------
//! Arsenal boxes open their inventory with this action. If the Game Master turned the box into a
//! TFP arsenal, the TFP arsenal menu opens instead of the vanilla inventory.
modded class SCR_OpenStorageAction
{
	#ifndef DISABLE_INVENTORY
	//------------------------------------------------------------------------------------------------
	override protected void PerformActionInternal(SCR_InventoryStorageManagerComponent manager, IEntity pOwnerEntity, IEntity pUserEntity)
	{
		SCR_ArsenalComponent arsenal = TFP_GetArsenal(pOwnerEntity);
		if (arsenal)
		{
			TFP_ArsenalMenu.OpenForPlayer(arsenal);
			return;
		}

		super.PerformActionInternal(manager, pOwnerEntity, pUserEntity);
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		if (TFP_GetArsenal(GetOwner()))
		{
			outName = "Open Arsenal";
			return true;
		}

		return super.GetActionNameScript(outName);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Arsenal component if the entity is an arsenal in TFP mode
	protected SCR_ArsenalComponent TFP_GetArsenal(IEntity owner)
	{
		if (!owner)
			return null;

		SCR_ArsenalComponent arsenal = SCR_ArsenalComponent.FindArsenalComponent(owner);
		if (!arsenal || !arsenal.TFP_IsEnabled())
			return null;

		return arsenal;
	}
	#endif
}
