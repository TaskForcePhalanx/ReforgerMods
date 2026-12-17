//------------------------------------------------------------------------------------------------
//! TFP down system: revive requests from the medical menu.
//! The menu runs on the medic's client, the revive itself has to happen on the server.
modded class SCR_PlayerController : PlayerController
{
	//! Server: patient currently being revived by this player (only one at a time)
	protected RplId m_TFP_RevivePatientId = RplId.Invalid();

	//! Client: hotkey for the medical menu is registered
	protected bool m_bTFP_HotkeyRegistered;

	//------------------------------------------------------------------------------------------------
	override void OnControlledEntityChanged(IEntity from, IEntity to)
	{
		super.OnControlledEntityChanged(from, to);

		if (m_bTFP_HotkeyRegistered || !to || SCR_PlayerController.GetLocalControlledEntity() != to)
			return;

		InputManager inputManager = GetGame().GetInputManager();
		if (!inputManager)
			return;

		inputManager.AddActionListener("TFP_OpenMedicalMenu", EActionTrigger.DOWN, TFP_OnMedicalMenuHotkey);
		m_bTFP_HotkeyRegistered = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Hotkey (default H): open the medical menu for the nearest wounded or downed person in reach
	protected void TFP_OnMedicalMenuHotkey()
	{
		if (GetGame().GetMenuManager().IsAnyMenuOpen())
			return;

		SCR_ChimeraCharacter user = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		if (!user)
			return;

		SCR_ChimeraCharacter target = TFP_MedicalMenuUtils.FindNearestPatient(user);
		if (!target)
		{
			SCR_HintManagerComponent.ShowCustomHint("Nobody to treat within reach", "Medical Menu", 2);
			return;
		}

		TFP_MedicalMenu.OpenFor(target);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: ask the server to revive the given downed character
	void TFP_RequestRevive(IEntity patient)
	{
		if (!patient)
			return;

		Rpc(RpcAsk_TFP_Revive, Replication.FindItemId(patient));
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_Revive(RplId patientId)
	{
		if (m_TFP_RevivePatientId.IsValid())
		{
			TFP_SendReviveFeedback("You are already reviving someone", false);
			return;
		}

		string reason;
		if (!TFP_CheckRevive(patientId, reason))
		{
			TFP_SendReviveFeedback(reason, false);
			return;
		}

		float duration = TFP_ReviveSettings.Get().m_fReviveDuration;
		if (duration <= 0)
		{
			// Slap: instant
			TFP_FinishRevive(patientId);
			return;
		}

		m_TFP_RevivePatientId = patientId;
		GetGame().GetCallqueue().CallLater(TFP_FinishRevive, duration * 1000, false, patientId);

		TFP_SendReviveFeedback("Waking the patient... stay close (" + TFP_ReviveUtils.FormatTime(duration) + ")", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: revive timer finished, check everything again and revive
	protected void TFP_FinishRevive(RplId patientId)
	{
		m_TFP_RevivePatientId = RplId.Invalid();

		string reason;
		if (!TFP_CheckRevive(patientId, reason))
		{
			TFP_SendReviveFeedback("Slap failed: " + reason, false);
			return;
		}

		IEntity patient = Replication.FindItem(patientId);
		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(SCR_ChimeraCharacter.Cast(patient));
		if (!damageManager || !damageManager.TFP_Revive(reason))
		{
			TFP_SendReviveFeedback("Slap failed: " + reason, false);
			return;
		}

		TFP_MedicalHistory.Add(patient, TFP_MedicalHistory.GetActorName(GetControlledEntity()), "Woke the patient up");

		TFP_SendReviveFeedback("The patient woke up", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: ask the server for the treatment history of the patient shown in the medical menu
	void TFP_RequestHistory(IEntity patient)
	{
		if (patient)
			Rpc(RpcAsk_TFP_History, Replication.FindItemId(patient));
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_History(RplId patientId)
	{
		if (!patientId.IsValid())
			return;

		Rpc(RpcDo_TFP_History, patientId, TFP_MedicalHistory.Serialize(patientId));
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_History(RplId patientId, string data)
	{
		TFP_MedicalHistory.SetClientData(patientId, data);
	}

	//------------------------------------------------------------------------------------------------
	//! Client: ask the server to start CPR on the given downed character
	void TFP_RequestCPR(IEntity patient)
	{
		if (patient)
			Rpc(RpcAsk_TFP_StartCPR, Replication.FindItemId(patient));
	}

	//------------------------------------------------------------------------------------------------
	//! Client: stop the CPR this player performs
	void TFP_RequestStopCPR(IEntity patient)
	{
		if (patient)
			Rpc(RpcAsk_TFP_StopCPR, Replication.FindItemId(patient));
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_StartCPR(RplId patientId)
	{
		string reason;
		SCR_CharacterDamageManagerComponent damageManager = TFP_FindPatient(patientId, reason);
		if (!damageManager || !damageManager.TFP_StartCPR(GetPlayerId(), reason))
		{
			TFP_SendFeedback(reason, false);
			return;
		}

		TFP_SendFeedback("Performing CPR... stay close to the patient", true);
		TFP_SetCPRHint(true);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_TFP_StopCPR(RplId patientId)
	{
		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId)));
		if (damageManager && damageManager.TFP_GetCPRMedicId() == GetPlayerId())
			damageManager.TFP_StopCPR("CPR stopped", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: checks medic and patient state and distance, returns the patient's damage manager
	protected SCR_CharacterDamageManagerComponent TFP_FindPatient(RplId patientId, out string reason)
	{
		SCR_ChimeraCharacter medic = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		if (!medic)
		{
			reason = "No medic";
			return null;
		}

		CharacterControllerComponent medicController = medic.GetCharacterController();
		if (!medicController || medicController.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			reason = "You are incapacitated";
			return null;
		}

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		if (!patient || patient == medic)
		{
			reason = "No patient";
			return null;
		}

		CharacterControllerComponent patientController = patient.GetCharacterController();
		if (!patientController || patientController.GetLifeState() == ECharacterLifeState.DEAD)
		{
			reason = "Patient is dead";
			return null;
		}

		if (vector.Distance(medic.GetOrigin(), patient.GetOrigin()) > TFP_ReviveSettings.Get().m_fReviveMaxDistance)
		{
			reason = "Patient is too far away";
			return null;
		}

		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(patient);
		if (!damageManager)
			reason = "No patient";

		return damageManager;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: medic and patient state, distance, revive rules
	protected bool TFP_CheckRevive(RplId patientId, out string reason)
	{
		SCR_CharacterDamageManagerComponent patientDamageManager = TFP_FindPatient(patientId, reason);
		if (!patientDamageManager)
			return false;

		return patientDamageManager.TFP_CanRevive(reason);
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_SendReviveFeedback(string message, bool success)
	{
		TFP_SendFeedback(message, success);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: show a message in the medic's menu and as a hint
	void TFP_SendFeedback(string message, bool success)
	{
		Rpc(RpcDo_TFP_ReviveFeedback, message, success);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: show / hide the "stop CPR" key hint for the medic
	void TFP_SetCPRHint(bool show)
	{
		Rpc(RpcDo_TFP_CPRHint, show);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_CPRHint(bool show)
	{
		if (show)
			SCR_HintManagerComponent.ShowCustomHint("<action name='GetOut'/> Stop CPR (or walk away from the patient)", "CPR", 0);
		else
			SCR_HintManagerComponent.HideHint();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_TFP_ReviveFeedback(string message, bool success)
	{
		TFP_MedicalTreatment.Feedback(message, success);

		// Also visible when the menu was closed in the meantime
		SCR_HintManagerComponent.ShowCustomHint(message, "Revive", 4);
	}
}
