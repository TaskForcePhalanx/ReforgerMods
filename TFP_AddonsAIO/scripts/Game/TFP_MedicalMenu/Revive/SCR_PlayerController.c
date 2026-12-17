//------------------------------------------------------------------------------------------------
//! TFP down system: revive requests from the medical menu.
//! The menu runs on the medic's client, the revive itself has to happen on the server.
modded class SCR_PlayerController : PlayerController
{
	//! Server: patient currently being revived by this player (only one at a time)
	protected RplId m_TFP_RevivePatientId = RplId.Invalid();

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
		m_TFP_RevivePatientId = patientId;
		GetGame().GetCallqueue().CallLater(TFP_FinishRevive, duration * 1000, false, patientId);

		TFP_SendReviveFeedback("Reviving... stay close to the patient (" + TFP_ReviveUtils.FormatTime(duration) + ")", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: revive timer finished, check everything again and revive
	protected void TFP_FinishRevive(RplId patientId)
	{
		m_TFP_RevivePatientId = RplId.Invalid();

		string reason;
		if (!TFP_CheckRevive(patientId, reason))
		{
			TFP_SendReviveFeedback("Revive failed: " + reason, false);
			return;
		}

		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId)));
		if (!damageManager || !damageManager.TFP_Revive(reason))
		{
			TFP_SendReviveFeedback("Revive failed: " + reason, false);
			return;
		}

		TFP_SendReviveFeedback("Patient revived", true);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: medic and patient state, distance, revive rules
	protected bool TFP_CheckRevive(RplId patientId, out string reason)
	{
		SCR_ChimeraCharacter medic = SCR_ChimeraCharacter.Cast(GetControlledEntity());
		if (!medic)
		{
			reason = "No medic";
			return false;
		}

		CharacterControllerComponent medicController = medic.GetCharacterController();
		if (!medicController || medicController.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			reason = "You are incapacitated";
			return false;
		}

		SCR_ChimeraCharacter patient = SCR_ChimeraCharacter.Cast(Replication.FindItem(patientId));
		if (!patient || patient == medic)
		{
			reason = "No patient";
			return false;
		}

		CharacterControllerComponent patientController = patient.GetCharacterController();
		if (!patientController || patientController.GetLifeState() == ECharacterLifeState.DEAD)
		{
			reason = "Patient is dead";
			return false;
		}

		if (vector.Distance(medic.GetOrigin(), patient.GetOrigin()) > TFP_ReviveSettings.Get().m_fReviveMaxDistance)
		{
			reason = "Patient is too far away";
			return false;
		}

		SCR_CharacterDamageManagerComponent damageManager = TFP_ReviveUtils.GetDamageManager(patient);
		if (!damageManager)
		{
			reason = "No patient";
			return false;
		}

		return damageManager.TFP_CanRevive(reason);
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_SendReviveFeedback(string message, bool success)
	{
		Rpc(RpcDo_TFP_ReviveFeedback, message, success);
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
