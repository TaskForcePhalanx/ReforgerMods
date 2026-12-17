class TFP_SquadTeleportAttachmentComponentClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
//! Invisible helper that the Game Master puts on any object to turn it into a squad teleport terminal.
//! Lives on prefab TFP_SquadTeleportAttachment.et, which carries the teleport user actions.
//! The helper is spawned at the object's position (it does not follow the object) and deletes itself
//! when the object is deleted.
class TFP_SquadTeleportAttachmentComponent : ScriptComponent
{
	static const ResourceName PREFAB = "{5E8C1A04B7D3F2A9}Prefabs/Props/TFP_Respawn/TFP_SquadTeleportAttachment.et";

	//! Height of the helper above the object's origin (meters)
	protected static const float HEIGHT_OFFSET = 0.5;

	//! How often the server checks whether the object still exists (ms)
	protected static const int TARGET_CHECK_INTERVAL = 2000;

	protected static ref array<TFP_SquadTeleportAttachmentComponent> s_aInstances = {};

	[RplProp()]
	protected RplId m_TargetId = RplId.Invalid();

	protected IEntity m_Target;

	//------------------------------------------------------------------------------------------------
	//! \return Helper attached to the given object, on server and clients
	static TFP_SquadTeleportAttachmentComponent FindForTarget(IEntity target)
	{
		RplId targetId = GetRplId(target);
		if (!targetId.IsValid())
			return null;

		foreach (TFP_SquadTeleportAttachmentComponent instance : s_aInstances)
		{
			if (instance && instance.m_TargetId == targetId)
				return instance;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: spawn a helper for the object (does nothing if it already has one).
	static void Attach_S(notnull IEntity target)
	{
		if (FindForTarget(target) || !GetRplId(target).IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = target.GetOrigin() + Vector(0, HEIGHT_OFFSET, 0);

		IEntity helper = GetGame().SpawnEntityPrefab(Resource.Load(PREFAB), target.GetWorld(), params);
		if (!helper)
			return;

		TFP_SquadTeleportAttachmentComponent component = TFP_SquadTeleportAttachmentComponent.Cast(helper.FindComponent(TFP_SquadTeleportAttachmentComponent));
		if (component)
			component.SetTarget_S(target);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: remove the helper of the object.
	static void Detach_S(notnull IEntity target)
	{
		TFP_SquadTeleportAttachmentComponent component = FindForTarget(target);
		if (component)
			component.DeleteSelf_S();
	}

	//------------------------------------------------------------------------------------------------
	protected static RplId GetRplId(IEntity entity)
	{
		if (!entity)
			return RplId.Invalid();

		RplComponent rpl = RplComponent.Cast(entity.FindComponent(RplComponent));
		if (!rpl)
			return RplId.Invalid();

		return rpl.Id();
	}

	//------------------------------------------------------------------------------------------------
	protected void SetTarget_S(IEntity target)
	{
		m_Target = target;
		m_TargetId = GetRplId(target);
		Replication.BumpMe();

		GetGame().GetCallqueue().CallLater(CheckTarget_S, TARGET_CHECK_INTERVAL, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckTarget_S()
	{
		if (!m_Target)
			DeleteSelf_S();
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteSelf_S()
	{
		GetGame().GetCallqueue().Remove(CheckTarget_S);
		RplComponent.DeleteRplEntity(GetOwner(), false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		s_aInstances.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		s_aInstances.RemoveItem(this);
		GetGame().GetCallqueue().Remove(CheckTarget_S);
	}
}
