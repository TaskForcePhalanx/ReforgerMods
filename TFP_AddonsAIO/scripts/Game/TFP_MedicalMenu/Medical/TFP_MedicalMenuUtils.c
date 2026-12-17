//------------------------------------------------------------------------------------------------
//! Finds consumables in the medic's inventory that can be applied to a given body part of the patient
class TFP_MedicalItemPredicate : InventorySearchPredicate
{
	IEntity m_User;
	IEntity m_Target;
	ECharacterHitZoneGroup m_eGroup;

	//------------------------------------------------------------------------------------------------
	void TFP_MedicalItemPredicate()
	{
		QueryComponentTypes.Insert(SCR_ConsumableItemComponent);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsMatch(BaseInventoryStorageComponent storage, IEntity item, array<GenericComponent> queriedComponents, array<BaseItemAttributeData> queriedAttributes)
	{
		if (!m_User || !m_Target)
			return false;

		SCR_ConsumableItemComponent consumable = SCR_ConsumableItemComponent.Cast(queriedComponents[0]);
		if (!consumable)
			return false;

		SCR_ConsumableEffectHealthItems effect = SCR_ConsumableEffectHealthItems.Cast(consumable.GetConsumableEffect());
		if (!effect)
			return false;

		return effect.CanApplyEffectToHZ(m_Target, m_User, m_eGroup);
	}
}

//------------------------------------------------------------------------------------------------
//! One entry in the item list of the menu: all items of the same prefab are grouped
class TFP_MedicalItemEntry
{
	IEntity m_Item;          //!< First found item of that kind, this is the one that will be used
	string m_sName;
	int m_iCount;
	SCR_EConsumableType m_eType;
}

//------------------------------------------------------------------------------------------------
//! Static helpers for the medical menu
class TFP_MedicalMenuUtils
{
	static const string ACTION_NAME = "Open Medical Menu";

	//! Max distance in meters between medic and patient
	static const float MAX_DISTANCE = 3.0;

	//! Order in which body parts are listed in the menu
	static const ref array<ECharacterHitZoneGroup> BODY_PARTS = {
		ECharacterHitZoneGroup.HEAD,
		ECharacterHitZoneGroup.UPPERTORSO,
		ECharacterHitZoneGroup.LOWERTORSO,
		ECharacterHitZoneGroup.LEFTARM,
		ECharacterHitZoneGroup.RIGHTARM,
		ECharacterHitZoneGroup.LEFTLEG,
		ECharacterHitZoneGroup.RIGHTLEG
	};

	//------------------------------------------------------------------------------------------------
	//! Vanilla localization keys, same as in the inventory health panel
	static string GetBodyPartName(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.HEAD: return WidgetManager.Translate("#AR-Inventory_Head");
			case ECharacterHitZoneGroup.UPPERTORSO: return WidgetManager.Translate("#AR-Inventory_Chest");
			case ECharacterHitZoneGroup.LOWERTORSO: return WidgetManager.Translate("#AR-Inventory_Abdomen");
			case ECharacterHitZoneGroup.LEFTARM: return WidgetManager.Translate("#AR-Inventory_LeftArm");
			case ECharacterHitZoneGroup.RIGHTARM: return WidgetManager.Translate("#AR-Inventory_RightArm");
			case ECharacterHitZoneGroup.LEFTLEG: return WidgetManager.Translate("#AR-Inventory_LeftLeg");
			case ECharacterHitZoneGroup.RIGHTLEG: return WidgetManager.Translate("#AR-Inventory_RightLeg");
		}

		return group.ToString();
	}

	//------------------------------------------------------------------------------------------------
	static SCR_CharacterDamageManagerComponent GetDamageManager(IEntity character)
	{
		ChimeraCharacter char = ChimeraCharacter.Cast(character);
		if (!char)
			return null;

		return SCR_CharacterDamageManagerComponent.Cast(char.GetDamageManager());
	}

	//------------------------------------------------------------------------------------------------
	static bool IsBleeding(SCR_CharacterDamageManagerComponent damageMan, ECharacterHitZoneGroup group)
	{
		return damageMan.GetGroupDamageOverTime(group, EDamageType.BLEEDING) > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! Text for one body part button, e.g. "Left leg  62%  | BLEEDING | Tourniquet"
	static string GetBodyPartLabel(SCR_CharacterDamageManagerComponent damageMan, ECharacterHitZoneGroup group)
	{
		string label = GetBodyPartName(group);
		int health = Math.Round(damageMan.GetGroupHealthScaled(group) * 100);
		label += "  " + health.ToString() + "%";

		if (IsBleeding(damageMan, group))
			label += "  | BLEEDING";

		if (damageMan.GetGroupTourniquetted(group))
			label += "  | Tourniquet";

		if (damageMan.GetGroupIsBeingHealed(group))
			label += "  | being treated";

		return label;
	}

	//------------------------------------------------------------------------------------------------
	//! Overall patient state: name, consciousness, blood
	static string GetPatientSummary(SCR_ChimeraCharacter target)
	{
		string summary;

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(target);
		if (playerId > 0)
			summary = GetGame().GetPlayerManager().GetPlayerName(playerId);
		else
			summary = "AI soldier";

		CharacterControllerComponent controller = target.GetCharacterController();
		SCR_CharacterDamageManagerComponent downedDamageMan = GetDamageManager(target);
		if (controller && controller.GetLifeState() == ECharacterLifeState.DEAD)
		{
			summary += "  |  DEAD";
		}
		else if (downedDamageMan && downedDamageMan.TFP_IsDowned())
		{
			// TFP down system: needs a revive
			summary += "  |  DOWN";

			int pulse = downedDamageMan.TFP_GetPulse();
			if (pulse > 0)
				summary += "  |  Pulse: " + pulse.ToString() + " bpm";
			else if (pulse == 0 && downedDamageMan.TFP_IsCPRActive())
				summary += "  |  NO PULSE, CPR in progress";
			else if (pulse == 0)
				summary += "  |  NO PULSE, dies in " + TFP_ReviveUtils.FormatTime(downedDamageMan.TFP_GetArrestRemaining()) + ", CPR needed";
		}
		else if (controller && controller.IsUnconscious())
			summary += "  |  UNCONSCIOUS";
		else
			summary += "  |  conscious";

		SCR_CharacterDamageManagerComponent damageMan = GetDamageManager(target);
		if (damageMan)
		{
			SCR_CharacterBloodHitZone blood = damageMan.GetBloodHitZone();
			if (blood)
			{
				int bloodPercent = Math.Round(blood.GetHealthScaled() * 100);
				summary += "  |  Blood: " + bloodPercent.ToString() + "%";
			}

			if (damageMan.IsBleeding())
				summary += "  |  BLEEDING";
		}

		return summary;
	}

	//------------------------------------------------------------------------------------------------
	//! Can the medic (still) treat the patient?
	static bool CanTreat(SCR_ChimeraCharacter user, SCR_ChimeraCharacter target, out string reason)
	{
		if (!user || !target || user == target)
		{
			reason = "No patient";
			return false;
		}

		CharacterControllerComponent userController = user.GetCharacterController();
		if (!userController || userController.GetLifeState() != ECharacterLifeState.ALIVE)
		{
			reason = "You are incapacitated";
			return false;
		}

		CharacterControllerComponent targetController = target.GetCharacterController();
		if (!targetController || targetController.GetLifeState() == ECharacterLifeState.DEAD)
		{
			reason = "Patient is dead";
			return false;
		}

		if (vector.Distance(user.GetOrigin(), target.GetOrigin()) > MAX_DISTANCE)
		{
			reason = "Patient is too far away";
			return false;
		}

		return true;
	}

	protected static SCR_ChimeraCharacter s_PatientSearchUser;
	protected static SCR_ChimeraCharacter s_PatientSearchBest;
	protected static float s_fPatientSearchBestDistance;

	//------------------------------------------------------------------------------------------------
	//! Nearest other living character within treatment range (used by the hotkey)
	static SCR_ChimeraCharacter FindNearestPatient(SCR_ChimeraCharacter user)
	{
		s_PatientSearchUser = user;
		s_PatientSearchBest = null;
		s_fPatientSearchBestDistance = MAX_DISTANCE;

		GetGame().GetWorld().QueryEntitiesBySphere(user.GetOrigin(), MAX_DISTANCE, PatientSearchCallback);

		SCR_ChimeraCharacter result = s_PatientSearchBest;
		s_PatientSearchUser = null;
		s_PatientSearchBest = null;
		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool PatientSearchCallback(IEntity entity)
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		if (!character)
			return true;

		string reason;
		if (!CanTreat(s_PatientSearchUser, character, reason))
			return true;

		float distance = vector.Distance(s_PatientSearchUser.GetOrigin(), character.GetOrigin());
		if (distance < s_fPatientSearchBestDistance)
		{
			s_fPatientSearchBestDistance = distance;
			s_PatientSearchBest = character;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! All items in the medic's inventory that can be applied to the given body part, grouped by prefab
	static void FindApplicableItems(SCR_ChimeraCharacter user, SCR_ChimeraCharacter target, ECharacterHitZoneGroup group, notnull array<ref TFP_MedicalItemEntry> outEntries)
	{
		outEntries.Clear();

		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(user.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory)
			return;

		TFP_MedicalItemPredicate predicate = new TFP_MedicalItemPredicate();
		predicate.m_User = user;
		predicate.m_Target = target;
		predicate.m_eGroup = group;

		array<IEntity> items = {};
		inventory.FindItems(items, predicate);

		// Item currently held in the left hand is not in a storage, check it separately
		CharacterControllerComponent controller = user.GetCharacterController();
		if (controller)
		{
			IEntity inHand = controller.GetAttachedGadgetAtLeftHandSlot();
			if (inHand && !items.Contains(inHand) && IsApplicable(inHand, user, target, group))
				items.Insert(inHand);
		}

		map<ResourceName, TFP_MedicalItemEntry> byPrefab = new map<ResourceName, TFP_MedicalItemEntry>();
		foreach (IEntity item : items)
		{
			ResourceName prefab;
			EntityPrefabData prefabData = item.GetPrefabData();
			if (prefabData)
				prefab = prefabData.GetPrefabName();

			TFP_MedicalItemEntry entry;
			if (byPrefab.Find(prefab, entry))
			{
				entry.m_iCount++;
				continue;
			}

			entry = new TFP_MedicalItemEntry();
			entry.m_Item = item;
			entry.m_iCount = 1;
			entry.m_sName = GetItemName(item);

			SCR_ConsumableItemComponent consumable = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
			if (consumable)
				entry.m_eType = consumable.GetConsumableType();

			byPrefab.Insert(prefab, entry);
			outEntries.Insert(entry);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool IsApplicable(IEntity item, IEntity user, IEntity target, ECharacterHitZoneGroup group)
	{
		SCR_ConsumableItemComponent consumable = SCR_ConsumableItemComponent.Cast(item.FindComponent(SCR_ConsumableItemComponent));
		if (!consumable)
			return false;

		SCR_ConsumableEffectHealthItems effect = SCR_ConsumableEffectHealthItems.Cast(consumable.GetConsumableEffect());
		return effect && effect.CanApplyEffectToHZ(target, user, group);
	}

	//------------------------------------------------------------------------------------------------
	static string GetItemName(IEntity item)
	{
		InventoryItemComponent itemComp = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (itemComp && itemComp.GetAttributes() && itemComp.GetAttributes().GetUIInfo())
			return WidgetManager.Translate(itemComp.GetAttributes().GetUIInfo().GetName());

		return "Unknown item";
	}

	//------------------------------------------------------------------------------------------------
	//! Find the vanilla healing user action on the patient for the given body part and consumable type.
	//! Bandages and tourniquets must match the body part exactly, other types (saline, morphine, ...)
	//! fall back to any action of that type, because they are not bound to a specific limb.
	static SCR_HealingUserAction FindHealingAction(IEntity target, ECharacterHitZoneGroup group, SCR_EConsumableType type)
	{
		ActionsManagerComponent actionsManager = ActionsManagerComponent.Cast(target.FindComponent(ActionsManagerComponent));
		if (!actionsManager)
			return null;

		array<BaseUserAction> actions = {};
		actionsManager.GetActionsList(actions);

		SCR_HealingUserAction fallback;
		foreach (BaseUserAction baseAction : actions)
		{
			SCR_HealingUserAction action = SCR_HealingUserAction.Cast(baseAction);
			if (!action || action.TFP_GetConsumableType() != type)
				continue;

			if (action.GetUserActionGroup() == group)
				return action;

			if (!fallback)
				fallback = action;
		}

		if (type == SCR_EConsumableType.BANDAGE || type == SCR_EConsumableType.TOURNIQUET)
			return null;

		return fallback;
	}

	//------------------------------------------------------------------------------------------------
	//! The tourniquet action on the patient for that body part (used to remove a tourniquet)
	static SCR_TourniquetUserAction FindTourniquetAction(IEntity target, ECharacterHitZoneGroup group)
	{
		ActionsManagerComponent actionsManager = ActionsManagerComponent.Cast(target.FindComponent(ActionsManagerComponent));
		if (!actionsManager)
			return null;

		array<BaseUserAction> actions = {};
		actionsManager.GetActionsList(actions);

		foreach (BaseUserAction baseAction : actions)
		{
			SCR_TourniquetUserAction action = SCR_TourniquetUserAction.Cast(baseAction);
			if (action && action.GetUserActionGroup() == group)
				return action;
		}

		return null;
	}
}
