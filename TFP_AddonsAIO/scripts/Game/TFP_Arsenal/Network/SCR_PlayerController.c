void TFP_ArsenalFeedbackMethod(string message, bool success);
typedef func TFP_ArsenalFeedbackMethod;
typedef ScriptInvokerBase<TFP_ArsenalFeedbackMethod> TFP_ArsenalFeedbackInvoker;

//------------------------------------------------------------------------------------------------
//! Client -> server requests of the TFP arsenal (same approach as ACE: RPCs on the player controller,
//! which every client owns). All checks happen on the server in TFP_ArsenalServer.
modded class SCR_PlayerController
{
	protected static ref TFP_ArsenalFeedbackInvoker s_TFP_OnArsenalFeedback;

	//------------------------------------------------------------------------------------------------
	//! Local: invoked when the server answers an arsenal request (message is already translated)
	static TFP_ArsenalFeedbackInvoker TFP_GetOnArsenalFeedback()
	{
		if (!s_TFP_OnArsenalFeedback)
			s_TFP_OnArsenalFeedback = new TFP_ArsenalFeedbackInvoker();

		return s_TFP_OnArsenalFeedback;
	}

	//------------------------------------------------------------------------------------------------
	//! Local player controller (null on dedicated server)
	static SCR_PlayerController TFP_GetLocal()
	{
		return SCR_PlayerController.Cast(GetGame().GetPlayerController());
	}

	//------------------------------------------------------------------------------------------------
	//! Client: take/remove an item from a TFP arsenal
	//! \param[in] target container (ADD_TO_CONTAINER/REMOVE_FROM_CONTAINER) or weapon category (ATTACH/DETACH)
	//! \param[in] slot attachment slot id (ATTACH/DETACH)
	void TFP_Arsenal_RequestItem(SCR_ArsenalComponent arsenal, int catalogIndex, TFP_EArsenalRequest request, int target = 0, int slot = 0)
	{
		RplId arsenalId = TFP_ArsenalServer.GetArsenalId(arsenal);
		if (!arsenalId.IsValid())
		{
			Print("[TFP_Arsenal] Arsenal entity has no RplComponent", LogLevel.ERROR);
			return;
		}

		Rpc(RpcAsk_TFP_Arsenal_RequestItem, arsenalId, catalogIndex, request, target, slot);
	}

	//------------------------------------------------------------------------------------------------
	//! Client (Game Master): set mode and whitelist of an arsenal
	void TFP_Arsenal_RequestConfig(SCR_ArsenalComponent arsenal, TFP_EArsenalMode mode, notnull array<int> whitelist)
	{
		RplId arsenalId = TFP_ArsenalServer.GetArsenalId(arsenal);
		if (!arsenalId.IsValid())
		{
			Print("[TFP_Arsenal] Arsenal entity has no RplComponent", LogLevel.ERROR);
			return;
		}

		Rpc(RpcAsk_TFP_Arsenal_RequestConfig, arsenalId, mode, whitelist);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: send a feedback line to the owning client. "%1" in the message is replaced by the
	//! translated param (usually an item name / localization key).
	void TFP_Arsenal_SendFeedback(string message, bool success, string param = "")
	{
		// Single player / listen server host: the controller is local, call directly
		if (this == GetGame().GetPlayerController())
		{
			RpcDo_TFP_Arsenal_Feedback(message, success, param);
			return;
		}

		Rpc(RpcDo_TFP_Arsenal_Feedback, message, success, param);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Arsenal_RequestItem(RplId arsenalId, int catalogIndex, int request, int target, int slot)
	{
		TFP_ArsenalServer.HandleItemRequest(this, arsenalId, catalogIndex, request, target, slot);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: load a loadout on the own character
	void TFP_Arsenal_RequestLoadout(SCR_ArsenalComponent arsenal, string name, notnull array<string> lines)
	{
		RplId arsenalId = TFP_ArsenalServer.GetArsenalId(arsenal);
		if (!arsenalId.IsValid())
			return;

		Rpc(RpcAsk_TFP_Arsenal_RequestLoadout, arsenalId, name, lines);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Arsenal_RequestLoadout(RplId arsenalId, string name, array<string> lines)
	{
		TFP_ArsenalServer.HandleLoadoutApply(this, arsenalId, name, lines);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: share a loadout with everybody on the server
	void TFP_Arsenal_ShareLoadout(string name, notnull array<string> lines)
	{
		Rpc(RpcAsk_TFP_Arsenal_ShareLoadout, name, lines);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Arsenal_ShareLoadout(string name, array<string> lines)
	{
		TFP_ArsenalServer.HandleShare(this, name, lines);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: ask the server for the list of shared loadouts (answer: TFP_SharedLoadouts.GetOnClientChanged)
	void TFP_Arsenal_RequestSharedList()
	{
		Rpc(RpcAsk_TFP_Arsenal_RequestSharedList);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Arsenal_RequestSharedList()
	{
		TFP_Arsenal_SendSharedList();
	}

	//------------------------------------------------------------------------------------------------
	//! Client: remove a shared loadout (author or Game Master only)
	void TFP_Arsenal_DeleteShared(int id)
	{
		Rpc(RpcAsk_TFP_Arsenal_DeleteShared, id);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Arsenal_DeleteShared(int id)
	{
		TFP_ArsenalServer.HandleSharedDelete(this, id);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: send all shared loadouts to the owning client
	void TFP_Arsenal_SendSharedList()
	{
		bool isLocal = this == GetGame().GetPlayerController();

		if (isLocal)
			RpcDo_TFP_Arsenal_SharedBegin();
		else
			Rpc(RpcDo_TFP_Arsenal_SharedBegin);

		foreach (TFP_ArsenalLoadout loadout : TFP_SharedLoadouts.GetServerList())
		{
			if (isLocal)
				RpcDo_TFP_Arsenal_SharedItem(loadout.m_iId, loadout.m_sName, loadout.m_sAuthor, loadout.m_iAuthorPlayerId, loadout.m_aLines);
			else
				Rpc(RpcDo_TFP_Arsenal_SharedItem, loadout.m_iId, loadout.m_sName, loadout.m_sAuthor, loadout.m_iAuthorPlayerId, loadout.m_aLines);
		}

		if (isLocal)
			RpcDo_TFP_Arsenal_SharedEnd();
		else
			Rpc(RpcDo_TFP_Arsenal_SharedEnd);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_Arsenal_SharedBegin()
	{
		TFP_SharedLoadouts.ClientBegin();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_Arsenal_SharedItem(int id, string name, string author, int authorPlayerId, array<string> lines)
	{
		TFP_ArsenalLoadout loadout = new TFP_ArsenalLoadout();
		loadout.m_iId = id;
		loadout.m_sName = name;
		loadout.m_sAuthor = author;
		loadout.m_iAuthorPlayerId = authorPlayerId;
		if (lines)
			loadout.m_aLines.Copy(lines);

		TFP_SharedLoadouts.ClientAdd(loadout);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_Arsenal_SharedEnd()
	{
		TFP_SharedLoadouts.ClientEnd();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Arsenal_RequestConfig(RplId arsenalId, int mode, array<int> whitelist)
	{
		TFP_ArsenalServer.HandleConfigRequest(this, arsenalId, mode, whitelist);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_Arsenal_Feedback(string message, bool success, string param)
	{
		string text = message;
		if (!param.IsEmpty())
			text = WidgetManager.Translate(message, WidgetManager.Translate(param));

		if (s_TFP_OnArsenalFeedback)
			s_TFP_OnArsenalFeedback.Invoke(text, success);
	}
}
