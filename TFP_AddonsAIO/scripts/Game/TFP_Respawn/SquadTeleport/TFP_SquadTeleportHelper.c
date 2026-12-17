//! Shared logic of the squad teleport terminal.
//! Client side: which squads are listed and how they are named.
//! Server side: which squad member is the teleport target and where the player lands.
class TFP_SquadTeleportHelper
{
	//! Lower-case keywords. A squad member whose character prefab or loadout name contains one of them counts as medic.
	static const ref array<string> MEDIC_KEYWORDS = {"medic", "corpsman", "sanit"};

	//! Radius around the target in which a free spot is searched (meters).
	static const float LANDING_SEARCH_RADIUS = 5;

	//! Target priorities, higher wins.
	protected static const int PRIORITY_MEMBER = 1;
	protected static const int PRIORITY_LEADER = 2;
	protected static const int PRIORITY_MEDIC = 3;

	//------------------------------------------------------------------------------------------------
	//! Playable groups of the faction that have at least one player, sorted by group ID (stable order on all machines).
	static array<SCR_AIGroup> GetOccupiedGroups(Faction faction)
	{
		array<SCR_AIGroup> result = {};
		if (!faction)
			return result;

		SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
		if (!groupsManager)
			return result;

		foreach (SCR_AIGroup group : groupsManager.GetSortedPlayableGroupsByFaction(faction))
		{
			if (group && group.GetPlayerCount() > 0)
				result.Insert(group);
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! \return Group shown in the given terminal slot, or null if there are fewer occupied groups than slots.
	static SCR_AIGroup GetGroupBySlot(Faction faction, int slot)
	{
		array<SCR_AIGroup> groups = GetOccupiedGroups(faction);
		if (slot < 0 || slot >= groups.Count())
			return null;

		return groups[slot];
	}

	//------------------------------------------------------------------------------------------------
	//! Client side display name: custom group name if set, otherwise the translated callsign (e.g. "Alpha 1-1").
	static string GetGroupDisplayName(notnull SCR_AIGroup group)
	{
		string customName = group.GetCustomName();
		if (!customName.IsEmpty())
			return customName;

		string company, platoon, squad, character, format;
		group.GetCallsigns(company, platoon, squad, character, format);
		if (format.IsEmpty())
			return string.Format("Squad %1", group.GetGroupID());

		return WidgetManager.Translate(format, company, platoon, squad, character);
	}

	//------------------------------------------------------------------------------------------------
	//! \return True if the player has a living, conscious character on foot.
	static bool IsAvailableCharacter(IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character)
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		return !character.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsMedic(int playerId, notnull IEntity entity)
	{
		array<string> names = {};

		EntityPrefabData prefabData = entity.GetPrefabData();
		if (prefabData)
			names.Insert(prefabData.GetPrefabName());

		PlayerController playerController = GetGame().GetPlayerManager().GetPlayerController(playerId);
		if (playerController)
		{
			SCR_PlayerLoadoutComponent loadoutComponent = SCR_PlayerLoadoutComponent.Cast(playerController.FindComponent(SCR_PlayerLoadoutComponent));
			if (loadoutComponent && loadoutComponent.GetLoadout())
				names.Insert(loadoutComponent.GetLoadout().GetLoadoutName());
		}

		foreach (string name : names)
		{
			name.ToLower();
			foreach (string keyword : MEDIC_KEYWORDS)
			{
				if (name.Contains(keyword))
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: pick the teleport target in the group. Medic first, then squad leader, then any other member.
	//! Dead, unconscious and mounted members are skipped.
	static IEntity FindTarget_S(notnull SCR_AIGroup group, int requesterId)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		int leaderId = group.GetLeaderID();

		IEntity bestTarget;
		int bestPriority;

		foreach (int playerId : group.GetPlayerIDs())
		{
			if (playerId == requesterId)
				continue;

			IEntity entity = playerManager.GetPlayerControlledEntity(playerId);
			if (!IsAvailableCharacter(entity))
				continue;

			int priority = PRIORITY_MEMBER;
			if (IsMedic(playerId, entity))
				priority = PRIORITY_MEDIC;
			else if (playerId == leaderId)
				priority = PRIORITY_LEADER;

			if (priority > bestPriority)
			{
				bestPriority = priority;
				bestTarget = entity;
			}
		}

		return bestTarget;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: validate the request and find the landing position.
	//! \return Empty string on success, otherwise a reason that is shown to the player.
	static string ResolveTeleport_S(int requesterId, int groupId, out vector position)
	{
		IEntity requester = GetGame().GetPlayerManager().GetPlayerControlledEntity(requesterId);
		if (!IsAvailableCharacter(requester))
			return "You cannot teleport right now.";

		SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
		if (!groupsManager)
			return "No group system in this mission.";

		SCR_AIGroup group = groupsManager.FindGroup(groupId);
		if (!group)
			return "This squad no longer exists.";

		if (group.GetFaction() != SCR_FactionManager.SGetPlayerFaction(requesterId))
			return "You can only teleport to squads of your own faction.";

		IEntity target = FindTarget_S(group, requesterId);
		if (!target)
			return "No squad member available. Everyone is down or in a vehicle.";

		vector targetPosition = target.GetOrigin();
		if (!SCR_WorldTools.FindEmptyTerrainPosition(position, targetPosition, LANDING_SEARCH_RADIUS))
			position = targetPosition;

		return string.Empty;
	}
}
