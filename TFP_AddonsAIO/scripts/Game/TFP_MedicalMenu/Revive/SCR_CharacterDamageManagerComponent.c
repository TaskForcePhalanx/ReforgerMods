//------------------------------------------------------------------------------------------------
//! TFP down system (Arma 3 / ACE3 style):
//! - A hit that would kill a player puts them "down" (unconscious) instead.
//! - Downed characters stay unconscious until a medic revives them (see TFP_Revive / medical menu).
//! - There is no fixed down timer. They die only from physiology: blood loss (blood hit zone destroyed,
//!   vanilla rule) or cardiac arrest without CPR (see TFP_UpdatePulse).
//! - Single hits that are far above a body part's max health (big caliber headshots, explosions)
//!   still kill instantly.
//! - Game Master kills and the pause menu "Respawn" (CharacterControllerComponent.ForceDeath) still work.
//!
//! All decisions are made on the server. Downed state and remaining time are replicated for the UI.
modded class SCR_CharacterDamageManagerComponent : SCR_DamageManagerComponent
{
	[RplProp()]
	protected bool m_bTFP_Downed;

	//! Set when the next lethal damage / Kill() must not be prevented anymore
	//! Heart rate in beats per minute while downed, 0 = cardiac arrest (no pulse), -1 = not downed
	[RplProp()]
	protected int m_iTFP_Pulse = -1;

	//! Seconds until death by cardiac arrest, -1 = heart is beating
	[RplProp()]
	protected float m_fTFP_ArrestRemaining = -1;

	//! True while a medic performs CPR on this character
	[RplProp()]
	protected bool m_bTFP_CPRActive;

	//! Server: player id of the medic doing CPR, -1 = none
	protected int m_iTFP_CPRMedicId = -1;

	//! Server: seconds of the current CPR cycle
	protected float m_fTFP_CPRProgress;

	protected TFP_CPRHelperCompartment m_TFP_CPRHelper;

	protected static const ResourceName TFP_CPR_HELPER_PREFAB = "{9C4C44A85E927A99}Prefabs/Helpers/TFP_CPRHelperCompartment.et";

	protected bool m_bTFP_LethalAllowed;

	protected bool m_bTFP_GoDownScheduled;

	//! Server: world times (ms) at which the active morphine doses / the epinephrine wear off
	protected ref array<float> m_aTFP_MorphineEnds = {};
	protected float m_fTFP_EpinephrineEnd;
	protected float m_fTFP_AutoWakeTimer;

	//------------------------------------------------------------------------------------------------
	//! Replicated: true while the character is down and needs a revive
	bool TFP_IsDowned()
	{
		return m_bTFP_Downed;
	}

	//------------------------------------------------------------------------------------------------
	//! Replicated: heart rate (bpm) of a downed character. 0 = no pulse, -1 = not downed
	int TFP_GetPulse()
	{
		if (!m_bTFP_Downed)
			return -1;

		return m_iTFP_Pulse;
	}

	//------------------------------------------------------------------------------------------------
	//! Replicated: true while somebody performs CPR on this character
	bool TFP_IsCPRActive()
	{
		return m_bTFP_Downed && m_bTFP_CPRActive;
	}

	//------------------------------------------------------------------------------------------------
	//! Replicated: seconds until a character without pulse dies, -1 if the heart is beating
	float TFP_GetArrestRemaining()
	{
		if (!m_bTFP_Downed)
			return -1;

		return m_fTFP_ArrestRemaining;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only: true if death of this character must currently be turned into "down"
	bool TFP_IsDeathPrevented()
	{
		if (!Replication.IsServer() || m_bTFP_LethalAllowed)
			return false;

		if (!TFP_ReviveSettings.GetFor(GetOwner()).m_bEnabled)
			return false;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		if (!character)
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		// No blood left is not an instant death either: the heart stops and the cardiac arrest timer decides
		// (CPR holds it, saline brings the blood back)

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Every killing path in script ends here (vanilla UpdateConsciousness, vehicle destruction, scenario framework, ...)
	override void Kill(notnull Instigator instigator)
	{
		if (instigator.GetInstigatorType() != InstigatorType.INSTIGATOR_GM && TFP_IsDeathPrevented())
		{
			TFP_GoDown();
			return;
		}

		super.Kill(instigator);
	}

	//------------------------------------------------------------------------------------------------
	//! While downed, vanilla must not wake the character up on its own
	override protected bool ShouldBeUnconscious()
	{
		if (m_bTFP_Downed)
			return true;

		return super.ShouldBeUnconscious();
	}

	//------------------------------------------------------------------------------------------------
	//! The down system needs unconsciousness, even if the game mode disabled it
	override bool GetPermitUnconsciousness()
	{
		if (m_bTFP_Downed)
			return true;

		if (Replication.IsServer() && TFP_ReviveSettings.GetFor(GetOwner()).m_bEnabled)
			return true;

		return super.GetPermitUnconsciousness();
	}

	//------------------------------------------------------------------------------------------------
	//! Runs before a hit zone takes damage (and before vanilla passes it on to other hit zones).
	//! 1) Decide whether this hit is so heavy that it must kill (instakill rules).
	//! 2) If the default hit zone would be destroyed, reduce the damage so the character survives with 1 HP.
	override bool HijackDamageHandling(notnull BaseDamageContext damageContext)
	{
		if (Replication.IsServer() && damageContext.damageValue > 0 && TFP_IsDeathPrevented())
		{
			HitZone struck = damageContext.struckHitZone;
			bool isDot = DotDamageEffect.Cast(damageContext.damageEffect) != null;

			if (struck && !isDot && TFP_IsInstakill(struck, damageContext))
			{
				// Let this hit through unclamped and make sure the character really dies,
				// even if the hit alone does not destroy the default hit zone
				m_bTFP_LethalAllowed = true;
				GetGame().GetCallqueue().Call(TFP_ExecuteInstakill);
			}
			else if (struck && struck == GetDefaultHitZone() && !SCR_CharacterHealthHitZone.Cast(struck))
			{
				// The health hit zone clamps itself (see SCR_CharacterHealthHitZone.c), this covers other default hit zones
				float effective = struck.ComputeEffectiveDamage(damageContext, isDot);
				float health = struck.GetHealth();
				if (effective >= health)
				{
					TFP_ScheduleGoDown();
					if (health <= 1)
						return true; // drop the damage completely

					damageContext.damageValue *= (health - 1) / effective;
				}
			}
		}

		return super.HijackDamageHandling(damageContext);
	}

	//------------------------------------------------------------------------------------------------
	//! Instakill rules: one hit far above the max health of the struck body part
	protected bool TFP_IsInstakill(notnull HitZone struck, notnull BaseDamageContext damageContext)
	{
		SCR_CharacterHitZone physical = SCR_CharacterHitZone.Cast(struck);
		if (!physical)
			return false;

		float effective = physical.ComputeEffectiveDamage(damageContext, false);
		float maxHealth = physical.GetMaxHealth();
		if (maxHealth <= 0 || effective <= 0)
			return false;

		TFP_ReviveGroupSettings settings = TFP_ReviveSettings.GetFor(GetOwner());

		if (settings.m_fHeadshotInstakillFactor > 0 && SCR_CharacterHeadHitZone.Cast(physical) && effective >= maxHealth * settings.m_fHeadshotInstakillFactor)
		{
			Print(string.Format("[TFP_Revive] Instakill: headshot %1 dmg (head max %2)", effective, maxHealth), LogLevel.DEBUG);
			return true;
		}

		if (settings.m_fOverkillFactor > 0 && effective >= maxHealth * settings.m_fOverkillFactor)
		{
			Print(string.Format("[TFP_Revive] Instakill: %1 took %2 dmg (max %3)", physical.GetName(), effective, maxHealth), LogLevel.DEBUG);
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_ExecuteInstakill()
	{
		TFP_ClearDowned();
		m_bTFP_LethalAllowed = true;

		if (!IsDestroyed())
			Kill(GetInstigator());
	}

	//------------------------------------------------------------------------------------------------
	//! Go down on the next frame. Used from inside damage handling, where changing states directly is unsafe.
	void TFP_ScheduleGoDown()
	{
		if (m_bTFP_Downed || m_bTFP_GoDownScheduled)
			return;

		m_bTFP_GoDownScheduled = true;
		GetGame().GetCallqueue().Call(TFP_GoDown);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: put the character down (unconscious until revived or dead)
	void TFP_GoDown()
	{
		m_bTFP_GoDownScheduled = false;

		if (m_bTFP_Downed || !Replication.IsServer())
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		if (!character)
			return;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
			return;

		m_bTFP_Downed = true;

		Replication.BumpMe();

		UpdateConsciousness();
		TFP_UpdatePulse();

		GetGame().GetCallqueue().Remove(TFP_UpdateDownTimer);
		GetGame().GetCallqueue().CallLater(TFP_UpdateDownTimer, 1000, true);

		Print("[TFP_Revive] " + TFP_GetCharacterName() + " is down", LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Server, every second while downed
	protected void TFP_UpdateDownTimer()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		CharacterControllerComponent controller;
		if (character)
			controller = character.GetCharacterController();

		if (!m_bTFP_Downed || !controller || controller.GetLifeState() == ECharacterLifeState.DEAD)
		{
			TFP_ClearDowned();
			return;
		}

		TFP_UpdateCPR();

		if (TFP_UpdatePulse())
		{
			Print("[TFP_Revive] " + TFP_GetCharacterName() + " died: cardiac arrest", LogLevel.NORMAL);
			TFP_ClearDowned();
			m_bTFP_LethalAllowed = true;
			Kill(GetInstigator());
			return;
		}

		TFP_UpdateAutoWake();

	}

	//------------------------------------------------------------------------------------------------
	//! Server, once per second while downed: with a pulse and plenty of blood the patient may wake up on his own
	protected void TFP_UpdateAutoWake()
	{
		TFP_ReviveSettings settings = TFP_ReviveSettings.Get();
		if (settings.m_fAutoWakeChance <= 0 || !m_bTFP_Downed || m_iTFP_Pulse <= 0)
			return;

		HitZone blood = GetBloodHitZone();
		if (blood && blood.GetHealthScaled() < settings.m_fAutoWakeBloodScaled)
		{
			m_fTFP_AutoWakeTimer = 0;
			return;
		}

		m_fTFP_AutoWakeTimer += 1;
		if (m_fTFP_AutoWakeTimer < settings.m_fAutoWakeIntervalSeconds)
			return;

		m_fTFP_AutoWakeTimer = 0;
		if (Math.RandomFloat01() >= settings.m_fAutoWakeChance)
			return;

		string reason;
		if (TFP_Revive(reason))
			Print("[TFP_Revive] " + TFP_GetCharacterName() + " woke up on his own", LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once per second while downed. Heart rate follows the blood level: it rises while blood drops
	//! (60 bpm at full blood up to 140 bpm just above the cardiac arrest level) and stops below that level.
	//! Returns true if the character has been without pulse for too long and must die.
	protected bool TFP_UpdatePulse()
	{
		TFP_ReviveSettings settings = TFP_ReviveSettings.Get();
		float blood = 1;
		HitZone bloodHZ = GetBloodHitZone();
		if (bloodHZ)
			blood = bloodHZ.GetHealthScaled();

		int pulse;
		float arrest = m_fTFP_ArrestRemaining;
		float limit = settings.m_fCardiacArrestBloodScaled;

		// Once the heart has stopped it only restarts with CPR, not by itself when blood is restored
		if (blood < limit || m_iTFP_Pulse == 0 || (settings.m_bTestStartInCardiacArrest && m_iTFP_Pulse == -1))
		{
			pulse = 0;
			if (arrest < 0)
				arrest = settings.m_fCardiacArrestTimeout;
			else if (m_bTFP_CPRActive)
				arrest = settings.m_fCardiacArrestTimeout; // CPR keeps the patient alive: the timer starts over every second
			else
				arrest = Math.Max(arrest - 1, 0);
		}
		else
		{
			float lost = 0;
			if (limit < 1)
				lost = Math.Clamp((1 - blood) / (1 - limit), 0, 1);

			pulse = Math.Round(60 + lost * 80);
			if (TFP_GetActiveMorphineDoses() > 0)
				pulse = Math.Max(pulse - settings.m_fMorphinePulseReduction, 30);
			arrest = -1;
		}

		if (pulse != m_iTFP_Pulse || arrest != m_fTFP_ArrestRemaining)
		{
			m_iTFP_Pulse = pulse;
			m_fTFP_ArrestRemaining = arrest;
			Replication.BumpMe();
		}

		return arrest == 0;
	}

	//------------------------------------------------------------------------------------------------
	protected float TFP_Now()
	{
		return GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: number of morphine doses that are still active
	int TFP_GetActiveMorphineDoses()
	{
		float now = TFP_Now();
		for (int i = m_aTFP_MorphineEnds.Count() - 1; i >= 0; i--)
		{
			if (m_aTFP_MorphineEnds[i] <= now)
				m_aTFP_MorphineEnds.Remove(i);
		}

		return m_aTFP_MorphineEnds.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: epinephrine still active?
	bool TFP_IsEpinephrineActive()
	{
		return m_fTFP_EpinephrineEnd > TFP_Now();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a morphine dose was given. Lowers the heart rate while it is active, too many doses at once
	//! (or any dose with very low blood, by chance) cause a cardiac arrest.
	void TFP_OnMorphine(int medicPlayerId)
	{
		if (!Replication.IsServer())
			return;

		TFP_ReviveSettings settings = TFP_ReviveSettings.Get();
		TFP_GetActiveMorphineDoses();
		m_aTFP_MorphineEnds.Insert(TFP_Now() + settings.m_fMorphineDuration * 1000);

		bool overdose;
		if (settings.m_iMorphineOverdoseDoses > 0 && m_aTFP_MorphineEnds.Count() >= settings.m_iMorphineOverdoseDoses)
			overdose = true;

		HitZone bloodHZ = GetBloodHitZone();
		if (!overdose && bloodHZ && bloodHZ.GetHealthScaled() < settings.m_fMorphineLowBloodScaled && Math.RandomFloat01() < settings.m_fMorphineLowBloodArrestChance)
			overdose = true;

		Print("[TFP_Revive] Morphine given to " + TFP_GetCharacterName() + ", active doses " + m_aTFP_MorphineEnds.Count() + ", overdose " + overdose, LogLevel.NORMAL);

		if (m_bTFP_Downed)
			TFP_UpdatePulse();

		if (!overdose || !TFP_IsDeathPrevented())
			return;

		m_aTFP_MorphineEnds.Clear();

		if (!m_bTFP_Downed)
			TFP_GoDown();

		if (!m_bTFP_Downed)
			return;

		// Latch the cardiac arrest, only CPR brings the heart back
		m_iTFP_Pulse = 0;
		m_fTFP_ArrestRemaining = TFP_ReviveSettings.Get().m_fCardiacArrestTimeout;
		Replication.BumpMe();

		TFP_SendCPRFeedback(medicPlayerId, "Overdose! The heart stopped, start CPR", false);
		Print("[TFP_Revive] Morphine overdose: cardiac arrest of " + TFP_GetCharacterName(), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: can epinephrine be given? Only to a downed patient without pulse, not twice.
	bool TFP_CanGiveEpinephrine(out string reason)
	{
		if (!m_bTFP_Downed || m_iTFP_Pulse != 0)
		{
			reason = "Epinephrine only helps a patient in cardiac arrest";
			return false;
		}

		if (TFP_IsEpinephrineActive())
		{
			reason = "Epinephrine is already active";
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: epinephrine was given, raises the CPR success chance for a while
	void TFP_OnEpinephrine(int medicPlayerId)
	{
		if (!Replication.IsServer())
			return;

		m_fTFP_EpinephrineEnd = TFP_Now() + TFP_ReviveSettings.Get().m_fEpinephrineDuration * 1000;
		TFP_SendCPRFeedback(medicPlayerId, "Epinephrine given, CPR is more likely to restart the heart", true);
		Print("[TFP_Revive] Epinephrine given to " + TFP_GetCharacterName(), LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: can the given player start CPR on this character?
	bool TFP_CanStartCPR(out string reason)
	{
		if (!m_bTFP_Downed)
		{
			reason = "Patient is not down";
			return false;
		}

		if (m_iTFP_Pulse != 0)
		{
			reason = "Patient has a pulse, CPR is not needed";
			return false;
		}

		if (m_bTFP_CPRActive)
		{
			reason = "CPR is already being performed";
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: a medic starts CPR. The cardiac arrest timer pauses while CPR is performed
	bool TFP_StartCPR(int medicPlayerId, out string reason)
	{
		if (!Replication.IsServer() || !TFP_CanStartCPR(reason))
			return false;

		m_bTFP_CPRActive = true;
		m_iTFP_CPRMedicId = medicPlayerId;
		m_fTFP_CPRProgress = 0;
		Replication.BumpMe();

		Print("[TFP_Revive] CPR started on " + TFP_GetCharacterName(), LogLevel.NORMAL);
		TFP_MedicalHistory.Add(GetOwner(), TFP_MedicalHistory.GetActorName(GetGame().GetPlayerManager().GetPlayerControlledEntity(medicPlayerId)), "Started CPR");

		if (TFP_ReviveSettings.Get().m_bCPRAnimation)
			TFP_StartCPRAnimation(GetGame().GetPlayerManager().GetPlayerControlledEntity(medicPlayerId));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: spawn the invisible helper next to the patient. The medic enters it and plays the CPR animation.
	//! Everything here is optional: if it fails, CPR still works, only without animation.
	protected void TFP_StartCPRAnimation(IEntity medicEntity)
	{
		SCR_ChimeraCharacter medic = SCR_ChimeraCharacter.Cast(medicEntity);
		if (!medic || medic.IsInVehicle())
			return;

		Resource resource = Resource.Load(TFP_CPR_HELPER_PREFAB);
		if (!resource || !resource.IsValid())
		{
			Print("[TFP_CPR] Helper prefab could not be loaded, CPR runs without animation", LogLevel.WARNING);
			return;
		}

		// Kneel on the side of the patient that is closer to the medic: yaw +-90 degrees, 0.3 m to the side, 0.8 m back
		vector patientTransform[4];
		GetOwner().GetWorldTransform(patientTransform);
		vector patientAngles = Math3D.MatrixToAngles(patientTransform);

		vector bestTransform[4];
		vector sideTransform[4];
		vector angles;
		vector offset;
		float side;
		float distance;
		float bestDistance = float.MAX;
		for (int i = 0; i < 2; i++)
		{
			side = 1 - 2 * i;
			angles = patientAngles;
			angles[0] = angles[0] + 90 * side;
			Math3D.AnglesToMatrix(angles, sideTransform);
			offset = Vector(-0.3 * side, 0, -0.8);
			sideTransform[3] = patientTransform[3] + offset.Multiply3(sideTransform);

			distance = vector.DistanceSq(medic.GetOrigin(), sideTransform[3]);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				bestTransform = sideTransform;
			}
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform = bestTransform;

		m_TFP_CPRHelper = TFP_CPRHelperCompartment.Cast(GetGame().SpawnEntityPrefab(resource, null, params));
		if (m_TFP_CPRHelper)
			m_TFP_CPRHelper.Init(medic);
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_StopCPRAnimation()
	{
		if (!m_TFP_CPRHelper)
			return;

		m_TFP_CPRHelper.Terminate();
		m_TFP_CPRHelper = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: stop CPR. reason is sent to the medic, if there is one
	void TFP_StopCPR(string reason, bool success = false)
	{
		if (!m_bTFP_CPRActive)
			return;

		int medicId = m_iTFP_CPRMedicId;
		TFP_StopCPRAnimation();
		m_bTFP_CPRActive = false;
		m_iTFP_CPRMedicId = -1;
		Replication.BumpMe();

		SCR_PlayerController medicController = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(medicId));
		if (medicController)
			medicController.TFP_SetCPRHint(false);

		TFP_SendCPRFeedback(medicId, reason, success);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: medic that currently performs CPR (player id), -1 = none
	int TFP_GetCPRMedicId()
	{
		return m_iTFP_CPRMedicId;
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_SendCPRFeedback(int medicId, string message, bool success)
	{
		if (medicId <= 0 || message.IsEmpty())
			return;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(medicId));
		if (controller)
			controller.TFP_SendFeedback(message, success);
	}

	//------------------------------------------------------------------------------------------------
	//! Server, once per second while downed: check the medic and roll for a restart after every cycle
	protected void TFP_UpdateCPR()
	{
		if (!m_bTFP_CPRActive)
			return;

		if (m_iTFP_Pulse != 0)
		{
			TFP_StopCPR("");
			return;
		}

		SCR_ChimeraCharacter medic = SCR_ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(m_iTFP_CPRMedicId));
		CharacterControllerComponent medicController;
		if (medic)
			medicController = medic.GetCharacterController();

		if (!medic || !medicController || medicController.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			TFP_StopCPR("CPR stopped: you are incapacitated", false);
			return;
		}

		if (m_TFP_CPRHelper && m_TFP_CPRHelper.HasPerformerLeft())
		{
			TFP_StopCPR("CPR stopped: you left the patient", false);
			return;
		}

		TFP_ReviveSettings settings = TFP_ReviveSettings.Get();
		if (vector.Distance(medic.GetOrigin(), GetOwner().GetOrigin()) > settings.m_fReviveMaxDistance)
		{
			TFP_StopCPR("CPR stopped: patient is too far away", false);
			return;
		}

		m_fTFP_CPRProgress += 1;
		if (m_fTFP_CPRProgress < settings.m_fCPRCycleSeconds)
			return;

		m_fTFP_CPRProgress = 0;

		// Too little blood for the heart to restart: CPR only keeps the patient alive, saline has to bring the blood back
		HitZone blood = GetBloodHitZone();
		if (blood && blood.GetHealthScaled() < settings.m_fCardiacArrestBloodScaled)
		{
			TFP_SendCPRFeedback(m_iTFP_CPRMedicId, "Keep going. Blood is too low for the heart to restart, give saline", true);
			return;
		}

		float chance = settings.m_fCPRSuccessChance;
		if (TFP_IsEpinephrineActive())
			chance += settings.m_fEpinephrineCPRBonus;

		if (Math.RandomFloat01() >= chance)
		{
			TFP_SendCPRFeedback(m_iTFP_CPRMedicId, "CPR continues, no heartbeat yet...", true);
			return;
		}

		// Any non-zero value releases the cardiac arrest latch, TFP_UpdatePulse sets the real heart rate right after this
		m_iTFP_Pulse = 1;
		m_fTFP_ArrestRemaining = -1;
		Print("[TFP_Revive] CPR restarted the heart of " + TFP_GetCharacterName(), LogLevel.NORMAL);
		TFP_MedicalHistory.Add(GetOwner(), TFP_MedicalHistory.GetActorName(GetGame().GetPlayerManager().GetPlayerControlledEntity(m_iTFP_CPRMedicId)), "CPR restored the heartbeat");
		TFP_StopCPR("Heartbeat restored", true);
	}

	//------------------------------------------------------------------------------------------------
	protected void TFP_ClearDowned()
	{
		GetGame().GetCallqueue().Remove(TFP_UpdateDownTimer);

		if (!m_bTFP_Downed)
			return;

		m_bTFP_Downed = false;
		m_iTFP_Pulse = -1;
		m_fTFP_ArrestRemaining = -1;
		TFP_StopCPRAnimation();
		m_bTFP_CPRActive = false;
		m_iTFP_CPRMedicId = -1;
		m_fTFP_EpinephrineEnd = 0;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Server: can this character be revived right now? reason is shown to the medic.
	bool TFP_CanRevive(out string reason)
	{
		if (!m_bTFP_Downed)
		{
			reason = "Patient is not down";
			return false;
		}

		if (TFP_ReviveSettings.Get().m_bReviveRequiresNoBleeding && IsBleeding())
		{
			reason = "Stop all bleeding first";
			return false;
		}

		if (m_iTFP_Pulse == 0)
		{
			reason = "Patient has no pulse, restore blood volume (saline) first";
			return false;
		}

		HitZone blood = GetBloodHitZone();
		if (blood && blood.GetHealthScaled() < TFP_ReviveSettings.Get().m_fReviveMinBloodScaled)
		{
			reason = "Not enough blood to wake up (" + Math.Round(blood.GetHealthScaled() * 100).ToString() + "%), give saline first";
			return false;
		}

		// Same rule as vanilla ShouldBeUnconscious: below this blood level nobody wakes up
		if (blood && blood.GetDamageStateThreshold(blood.GetDamageState()) <= blood.GetDamageStateThreshold(ECharacterBloodState.UNCONSCIOUS))
		{
			reason = "Patient lost too much blood, give saline first";
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: wake the downed character up
	bool TFP_Revive(out string reason)
	{
		if (!Replication.IsServer() || !TFP_CanRevive(reason))
			return false;

		TFP_ClearDowned();
		m_bTFP_LethalAllowed = false;

		float minHealth = TFP_ReviveSettings.Get().m_fReviveHealthScaled;
		HitZone health = GetHitZoneByName("Health");
		if (!health)
			health = GetDefaultHitZone();

		if (health && health.GetHealthScaled() < minHealth)
			health.SetHealthScaled(minHealth);

		HitZone resilience = GetResilienceHitZone();
		if (resilience)
			resilience.SetHealthScaled(1);

		UpdateConsciousness();

		Print("[TFP_Revive] " + TFP_GetCharacterName() + " was revived", LogLevel.NORMAL);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected string TFP_GetCharacterName()
	{
		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(GetOwner());
		if (playerId > 0)
			return GetGame().GetPlayerManager().GetPlayerName(playerId);

		return "AI " + GetOwner().ToString();
	}
}
