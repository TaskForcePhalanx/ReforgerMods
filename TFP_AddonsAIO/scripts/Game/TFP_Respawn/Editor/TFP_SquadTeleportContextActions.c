//------------------------------------------------------------------------------------------------
//! Game Master context actions (right click on a placed object) that add or remove the squad
//! teleport on that object. Registered in Configs/Editor/ActionLists/Context/TempEdit.conf
//! with m_bIsServer 1, so Perform runs on the server.
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class TFP_SquadTeleportAddContextAction : SCR_BaseContextAction
{
	//------------------------------------------------------------------------------------------------
	static bool IsValidObject(SCR_EditableEntityComponent editableEntity)
	{
		if (!editableEntity || !editableEntity.GetOwner())
			return false;

		EEditableEntityType type = editableEntity.GetEntityType();
		return type == EEditableEntityType.GENERIC || type == EEditableEntityType.ITEM || type == EEditableEntityType.SYSTEM;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return IsValidObject(hoveredEntity) && !TFP_SquadTeleportAttachmentComponent.FindForTarget(hoveredEntity.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return CanBeShown(hoveredEntity, selectedEntities, cursorWorldPosition, flags);
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags, int param = -1)
	{
		if (IsValidObject(hoveredEntity))
			TFP_SquadTeleportAttachmentComponent.Attach_S(hoveredEntity.GetOwner());
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class TFP_SquadTeleportRemoveContextAction : SCR_BaseContextAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return hoveredEntity && TFP_SquadTeleportAttachmentComponent.FindForTarget(hoveredEntity.GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return CanBeShown(hoveredEntity, selectedEntities, cursorWorldPosition, flags);
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags, int param = -1)
	{
		if (hoveredEntity && hoveredEntity.GetOwner())
			TFP_SquadTeleportAttachmentComponent.Detach_S(hoveredEntity.GetOwner());
	}
}
