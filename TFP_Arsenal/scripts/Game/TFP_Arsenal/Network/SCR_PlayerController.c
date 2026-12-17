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
	void TFP_Arsenal_RequestItem(SCR_ArsenalComponent arsenal, int catalogIndex, TFP_EArsenalRequest request)
	{
		RplId arsenalId = TFP_ArsenalServer.GetArsenalId(arsenal);
		if (!arsenalId.IsValid())
		{
			Print("[TFP_Arsenal] Arsenal entity has no RplComponent", LogLevel.ERROR);
			return;
		}

		Rpc(RpcAsk_TFP_Arsenal_RequestItem, arsenalId, catalogIndex, request);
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
	protected void RpcAsk_TFP_Arsenal_RequestItem(RplId arsenalId, int catalogIndex, int request)
	{
		TFP_ArsenalServer.HandleItemRequest(this, arsenalId, catalogIndex, request);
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
