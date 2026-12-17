//! "Teleport to <squad>" action for the squad teleport terminal.
//! Put one action per slot on the terminal's ActionsManagerComponent (slot 0, 1, 2, ...).
//! Slot N shows the N-th squad of the user's faction that has players in it; unused slots are hidden.
//! The action itself is local; the request goes to the server through SCR_PlayerController.
class TFP_SquadTeleportUserAction : ScriptedUserAction
{
	[Attribute("0", desc: "Index in the list of occupied squads of the user's faction (0 = first squad).")]
	protected int m_iSquadSlot;

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup GetSlotGroup(IEntity user)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(user);
		if (!character)
			return null;

		return TFP_SquadTeleportHelper.GetGroupBySlot(character.GetFaction(), m_iSquadSlot);
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		// Slot 0 is always shown, so players see that the terminal works even without squads
		return m_iSquadSlot == 0 || GetSlotGroup(user) != null;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		SCR_AIGroup group = GetSlotGroup(user);
		if (!group)
		{
			SetCannotPerformReason("Join a squad first");
			return false;
		}

		int localPlayerId = SCR_PlayerController.GetLocalPlayerId();
		foreach (int playerId : group.GetPlayerIDs())
		{
			if (playerId != localPlayerId)
				return true;
		}

		SetCannotPerformReason("Only you are in this squad");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		SCR_AIGroup group = GetSlotGroup(SCR_PlayerController.GetLocalControlledEntity());
		if (!group)
		{
			outName = "Teleport to squad: no squads with players";
			return true;
		}

		outName = string.Format("Teleport to %1 (%2)", TFP_SquadTeleportHelper.GetGroupDisplayName(group), group.GetPlayerCount());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (pUserEntity != SCR_PlayerController.GetLocalControlledEntity())
			return;

		SCR_AIGroup group = GetSlotGroup(pUserEntity);
		if (!group)
			return;

		SCR_PlayerController playerController = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (playerController)
			playerController.TFP_RequestSquadTeleport(group.GetGroupID());
	}

	//------------------------------------------------------------------------------------------------
	override bool HasLocalEffectOnlyScript()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}
}
