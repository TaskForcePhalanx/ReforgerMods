//! Squad teleport networking: client asks the server, the server picks the target and
//! tells the owning client where to go (character movement is owner authoritative).
modded class SCR_PlayerController
{
	//! Server side anti-spam: minimum seconds between two teleport requests of one player.
	protected static const float TFP_SQUAD_TELEPORT_COOLDOWN = 3;

	protected float m_fTFP_LastSquadTeleportRequest = -1000;

	//------------------------------------------------------------------------------------------------
	//! Client: request a teleport to the given group.
	void TFP_RequestSquadTeleport(int groupId)
	{
		if (Replication.IsServer())
			RPC_TFP_RequestSquadTeleport_S(groupId);
		else
			Rpc(RPC_TFP_RequestSquadTeleport_S, groupId);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_TFP_RequestSquadTeleport_S(int groupId)
	{
		float now = GetGame().GetWorld().GetWorldTime() / 1000;
		if (now - m_fTFP_LastSquadTeleportRequest < TFP_SQUAD_TELEPORT_COOLDOWN)
			return;

		m_fTFP_LastSquadTeleportRequest = now;

		vector position;
		string error = TFP_SquadTeleportHelper.ResolveTeleport_S(GetPlayerId(), groupId, position);
		if (!error.IsEmpty())
		{
			if (TFP_IsLocalController())
				RPC_TFP_SquadTeleportFailed_O(error);
			else
				Rpc(RPC_TFP_SquadTeleportFailed_O, error);

			return;
		}

		if (TFP_IsLocalController())
			RPC_TFP_DoSquadTeleport_O(position);
		else
			Rpc(RPC_TFP_DoSquadTeleport_O, position);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RPC_TFP_DoSquadTeleport_O(vector position)
	{
		SCR_Global.TeleportLocalPlayer(position);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RPC_TFP_SquadTeleportFailed_O(string reason)
	{
		SCR_HintManagerComponent.ShowCustomHint(reason, "Squad teleport", 5);
	}

	//------------------------------------------------------------------------------------------------
	//! True on a listen server / in singleplayer when this controller belongs to the local player.
	protected bool TFP_IsLocalController()
	{
		return GetGame().GetPlayerController() == this;
	}
}
