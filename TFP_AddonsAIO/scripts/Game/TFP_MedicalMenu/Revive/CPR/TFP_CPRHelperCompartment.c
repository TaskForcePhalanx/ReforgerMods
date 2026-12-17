//------------------------------------------------------------------------------------------------
class TFP_CPRHelperCompartmentClass : GenericEntityClass
{
}

//------------------------------------------------------------------------------------------------
//! Invisible one-seat "vehicle" that plays the CPR animation (vanilla clips p_cro_revive_CPR_in/loop/out)
//! while the medic sits in it. The animation graph of the helper drives the medic's pose.
//!
//! Flow (server spawns, the medic's owner machine enters):
//!   Spawn next to the patient -> Init(medic) -> owner calls GetInVehicle -> In/Loop animation
//!   Terminate() -> owner calls GetOutVehicle (Out animation) -> helper deletes itself
//! If anything goes wrong, TFP_CPR animation is purely cosmetic: the CPR logic does not depend on it.
class TFP_CPRHelperCompartment : GenericEntity
{
	protected static const float DELETE_DELAY_MS = 1000;
	protected static const float FORCE_EJECT_DELAY_MS = 4000;
	protected static const int MAX_DELETE_TRIES = 10;

	//! Medic that performs the animation, replicated so the owner machine can enter the compartment
	[RplProp(onRplName: "OnPerformerChanged")]
	protected RplId m_PerformerId;

	//! Set by the server when the animation should end, the owner machine leaves the compartment
	[RplProp(onRplName: "OnTerminateChanged")]
	protected bool m_bTerminate;

	protected SCR_ChimeraCharacter m_Performer;
	protected bool m_bEntered;
	protected bool m_bDeleted;
	protected bool m_bSeenInside;
	protected int m_iDeleteTries;

	//------------------------------------------------------------------------------------------------
	//! Server: start the animation for the medic
	void Init(notnull SCR_ChimeraCharacter medic)
	{
		m_Performer = medic;
		m_PerformerId = Replication.FindItemId(medic);
		Replication.BumpMe();
		OnPerformerChanged();

		// Never leave a medic stuck in the helper or an orphaned helper behind
		GetGame().GetCallqueue().CallLater(CheckEntered, 5000);
	}

	//------------------------------------------------------------------------------------------------
	SCR_ChimeraCharacter GetPerformer()
	{
		return m_Performer;
	}

	//------------------------------------------------------------------------------------------------
	//! Runs on every machine when the performer is known. Only the machine that owns the medic enters
	protected void OnPerformerChanged()
	{
		m_Performer = SCR_ChimeraCharacter.Cast(Replication.FindItem(m_PerformerId));
		if (!m_Performer)
			return;

		RplComponent performerRpl = m_Performer.GetRplComponent();
		if (!performerRpl || !performerRpl.IsOwner())
			return;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(m_Performer.FindComponent(SCR_CompartmentAccessComponent));
		BaseCompartmentManagerComponent manager = BaseCompartmentManagerComponent.Cast(FindComponent(BaseCompartmentManagerComponent));
		if (!access || !manager)
			return;

		array<BaseCompartmentSlot> slots = {};
		manager.GetCompartments(slots);
		if (slots.IsEmpty())
			return;

		access.GetOnCompartmentEntered().Insert(OnCompartmentEntered);
		access.GetOnCompartmentLeft().Insert(OnCompartmentLeft);
		access.GetInVehicle(this, slots[0], true, -1, ECloseDoorAfterActions.INVALID, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCompartmentEntered(IEntity targetEntity, BaseCompartmentManagerComponent manager, int mgrID, int slotID, bool move)
	{
		m_bEntered = true;

		// Terminate() may have been called while the medic was still getting in
		if (m_bTerminate)
			LeaveCompartment(EGetOutType.ANIMATED);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCompartmentLeft(IEntity targetEntity, BaseCompartmentManagerComponent manager, int mgrID, int slotID, bool move)
	{
		m_bEntered = false;
		Detach();

		if (Replication.IsServer())
			DeleteWhenEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected void Detach()
	{
		if (!m_Performer)
			return;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(m_Performer.FindComponent(SCR_CompartmentAccessComponent));
		if (!access)
			return;

		access.GetOnCompartmentEntered().Remove(OnCompartmentEntered);
		access.GetOnCompartmentLeft().Remove(OnCompartmentLeft);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: end the animation, the medic stands up
	void Terminate()
	{
		if (m_bTerminate)
			return;

		m_bTerminate = true;
		Replication.BumpMe();
		OnTerminateChanged();

		GetGame().GetCallqueue().CallLater(DeleteWhenEmpty, FORCE_EJECT_DELAY_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTerminateChanged()
	{
		if (!m_bTerminate)
			return;

		if (m_bEntered)
			LeaveCompartment(EGetOutType.ANIMATED);

		// Owner machine: if the animated exit did not work, teleport the medic out
		GetGame().GetCallqueue().CallLater(ForceEject, FORCE_EJECT_DELAY_MS - 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! True while the medic is still inside the helper (he is a child entity of it)
	protected bool IsPerformerInside()
	{
		return m_Performer && m_Performer.GetParent() == this;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: true if the medic was inside the helper before but has left it on his own (exit key, moved away)
	bool HasPerformerLeft()
	{
		if (m_bTerminate || !Replication.IsServer())
			return false;

		if (IsPerformerInside())
		{
			m_bSeenInside = true;
			return false;
		}

		return m_bSeenInside;
	}

	//------------------------------------------------------------------------------------------------
	//! Owner machine: the medic must never stay in the invisible helper
	protected void ForceEject()
	{
		if (IsPerformerInside())
			LeaveCompartment(EGetOutType.TELEPORT);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: delete the helper, but never while the medic is still inside (deleting it would delete the medic)
	protected void DeleteWhenEmpty()
	{
		if (m_bDeleted || !Replication.IsServer())
			return;

		m_iDeleteTries++;
		if (IsPerformerInside() && m_iDeleteTries < MAX_DELETE_TRIES)
		{
			GetGame().GetCallqueue().CallLater(DeleteWhenEmpty, 1000);
			return;
		}

		if (IsPerformerInside())
		{
			Print("[TFP_CPR] Medic is still inside the CPR helper, helper is kept to avoid deleting him", LogLevel.ERROR);
			return;
		}

		DeleteLater();
	}

	//------------------------------------------------------------------------------------------------
	//! Owner machine: get out with the Out animation
	protected void LeaveCompartment(EGetOutType type)
	{
		if (!m_Performer)
			return;

		RplComponent performerRpl = m_Performer.GetRplComponent();
		if (!performerRpl || !performerRpl.IsOwner())
			return;

		SCR_CompartmentAccessComponent access = SCR_CompartmentAccessComponent.Cast(m_Performer.FindComponent(SCR_CompartmentAccessComponent));
		if (access)
			access.GetOutVehicle(type, -1, ECloseDoorAfterActions.INVALID, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: nobody got in after a while (e.g. broken assets) -> clean up
	protected void CheckEntered()
	{
		if (m_bDeleted || m_bTerminate || !Replication.IsServer() || IsPerformerInside())
			return;

		Print("[TFP_CPR] Medic did not enter the CPR animation helper, removing it (CPR itself still works)", LogLevel.WARNING);
		DeleteWhenEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteLater()
	{
		if (m_bDeleted)
			return;

		m_bDeleted = true;
		Detach();
		GetGame().GetCallqueue().CallLater(SCR_EntityHelper.DeleteEntityAndChildren, DELETE_DELAY_MS, false, this);
	}
}
