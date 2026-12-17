//------------------------------------------------------------------------------------------------
//! Runs one treatment request from the medical menu on the client of the medic.
//!
//! It does exactly what a player would do by hand, so all vanilla (and modded, e.g. ACE)
//! rules, animations, medic speed bonuses and replication stay intact:
//!   1. take the selected item into the left hand (vanilla gadget logic)
//!   2. perform the vanilla healing user action on the patient for that body part
//!      through the medic's ActionsPerformerComponent (same as pressing the action key)
class TFP_MedicalTreatment
{
	protected static ref TFP_MedicalTreatment s_Pending;

	//! Max time to wait for the item to arrive in the hand
	protected static const int EQUIP_TIMEOUT_MS = 5000;

	//! Right after equipping, the equip animation can still block the action for a moment
	protected static const int PERFORM_RETRY_DELAY_MS = 200;
	protected static const int PERFORM_MAX_RETRIES = 10;
	protected int m_iRetries;

	protected SCR_ChimeraCharacter m_User;
	protected SCR_ChimeraCharacter m_Target;
	protected ECharacterHitZoneGroup m_eGroup;
	protected IEntity m_Item;
	protected SCR_EConsumableType m_eType;
	protected SCR_CharacterControllerComponent m_Controller;

	//! Feedback to the menu (or anyone else): message, success
	protected static ref ScriptInvoker<string, bool> s_OnFeedback;

	//------------------------------------------------------------------------------------------------
	static ScriptInvoker<string, bool> GetOnFeedback()
	{
		if (!s_OnFeedback)
			s_OnFeedback = new ScriptInvoker<string, bool>();

		return s_OnFeedback;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsPending()
	{
		return s_Pending != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Apply a consumable item from the medic's inventory to a body part of the patient
	static void RequestApplyItem(SCR_ChimeraCharacter user, SCR_ChimeraCharacter target, ECharacterHitZoneGroup group, IEntity item)
	{
		if (s_Pending)
		{
			Feedback("Es läuft bereits eine Behandlung", false);
			return;
		}

		string reason;
		if (!TFP_MedicalMenuUtils.CanTreat(user, target, reason))
		{
			Feedback(reason, false);
			return;
		}

		if (!item || !TFP_MedicalMenuUtils.IsApplicable(item, user, target, group))
		{
			Feedback("Dieses Item kann hier nicht angewendet werden", false);
			return;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(user.GetCharacterController());
		if (!controller || controller.IsUsingItem())
		{
			Feedback("Du bist gerade beschäftigt", false);
			return;
		}

		SCR_ConsumableItemComponent consumable = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (!consumable)
			return;

		TFP_MedicalTreatment treatment = new TFP_MedicalTreatment();
		treatment.m_User = user;
		treatment.m_Target = target;
		treatment.m_eGroup = group;
		treatment.m_Item = item;
		treatment.m_eType = consumable.GetConsumableType();
		treatment.m_Controller = controller;
		s_Pending = treatment;

		treatment.Start();
	}

	//------------------------------------------------------------------------------------------------
	//! Remove a tourniquet from a body part of the patient
	static void RequestRemoveTourniquet(SCR_ChimeraCharacter user, SCR_ChimeraCharacter target, ECharacterHitZoneGroup group)
	{
		string reason;
		if (!TFP_MedicalMenuUtils.CanTreat(user, target, reason))
		{
			Feedback(reason, false);
			return;
		}

		SCR_TourniquetUserAction action = TFP_MedicalMenuUtils.FindTourniquetAction(target, group);
		if (!action || !action.CanBePerformed(user))
		{
			Feedback("Tourniquet kann nicht entfernt werden", false);
			return;
		}

		if (PerformUserAction(user, action))
			Feedback("Tourniquet wird entfernt", true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Start()
	{
		if (m_Controller.GetAttachedGadgetAtLeftHandSlot() == m_Item)
		{
			PerformTreatment();
			return;
		}

		SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(m_User);
		if (!gadgetManager)
		{
			Finish("Kein Gadget-Manager gefunden", false);
			return;
		}

		m_Controller.m_OnGadgetStateChangedInvoker.Insert(OnGadgetStateChanged);
		GetGame().GetCallqueue().CallLater(OnEquipTimeout, EQUIP_TIMEOUT_MS);

		gadgetManager.SetGadgetMode(m_Item, EGadgetMode.IN_HAND);
		Feedback("Nehme " + TFP_MedicalMenuUtils.GetItemName(m_Item) + " in die Hand ...", true);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnGadgetStateChanged(IEntity gadget, bool isInHand, bool isOnGround)
	{
		if (gadget != m_Item || !isInHand)
			return;

		CleanupEquipWait();
		PerformTreatment();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnEquipTimeout()
	{
		CleanupEquipWait();
		Finish("Item konnte nicht in die Hand genommen werden", false);
	}

	//------------------------------------------------------------------------------------------------
	protected void CleanupEquipWait()
	{
		GetGame().GetCallqueue().Remove(OnEquipTimeout);
		if (m_Controller)
			m_Controller.m_OnGadgetStateChangedInvoker.Remove(OnGadgetStateChanged);
	}

	//------------------------------------------------------------------------------------------------
	protected void PerformTreatment()
	{
		string reason;
		if (!TFP_MedicalMenuUtils.CanTreat(m_User, m_Target, reason))
		{
			Finish(reason, false);
			return;
		}

		SCR_HealingUserAction action = TFP_MedicalMenuUtils.FindHealingAction(m_Target, m_eGroup, m_eType);
		if (!action)
		{
			Finish("Keine passende Behandlungsaktion am Patienten gefunden", false);
			return;
		}

		if (!action.CanBeShown(m_User) || !action.CanBePerformed(m_User))
		{
			if (m_iRetries < PERFORM_MAX_RETRIES)
			{
				m_iRetries++;
				GetGame().GetCallqueue().CallLater(PerformTreatment, PERFORM_RETRY_DELAY_MS);
				return;
			}

			string cannotReason = action.GetCannotPerformReason();
			if (cannotReason.IsEmpty())
				cannotReason = "Behandlung aktuell nicht möglich";
			else
				cannotReason = WidgetManager.Translate(cannotReason);

			Finish(cannotReason, false);
			return;
		}

		if (!PerformUserAction(m_User, action))
		{
			Finish("Aktion konnte nicht ausgeführt werden", false);
			return;
		}

		Finish(TFP_MedicalMenuUtils.GetItemName(m_Item) + " -> " + TFP_MedicalMenuUtils.GetBodyPartName(m_eGroup), true);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool PerformUserAction(SCR_ChimeraCharacter user, BaseUserAction action)
	{
		ActionsPerformerComponent performer = ActionsPerformerComponent.Cast(user.FindComponent(ActionsPerformerComponent));
		if (!performer)
			return false;

		performer.PerformAction(action);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish(string message, bool success)
	{
		s_Pending = null;
		Feedback(message, success);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Feedback(string message, bool success)
	{
		if (!success)
			Print("[TFP_MedicalMenu] " + message, LogLevel.WARNING);

		if (s_OnFeedback)
			s_OnFeedback.Invoke(message, success);
	}
}
