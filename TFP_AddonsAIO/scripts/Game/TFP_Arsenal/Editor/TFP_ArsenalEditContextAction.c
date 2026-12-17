//------------------------------------------------------------------------------------------------
//! Game Master context action (right click on an arsenal box): opens the TFP arsenal editor where
//! the Game Master picks the mode (vanilla / full / whitelist) and the allowed items.
//! Registered in Configs/Editor/ActionLists/Context/TempEdit.conf.
[BaseContainerProps(), SCR_BaseContainerCustomTitleUIInfo("m_Info")]
class TFP_ArsenalEditContextAction : SCR_BaseContextAction
{
	//------------------------------------------------------------------------------------------------
	override bool IsServer()
	{
		// Opens a local menu, the menu sends the result to the server itself
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return GetArsenal(hoveredEntity) != null;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformed(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags)
	{
		return GetArsenal(hoveredEntity) != null;
	}

	//------------------------------------------------------------------------------------------------
	override void Perform(SCR_EditableEntityComponent hoveredEntity, notnull set<SCR_EditableEntityComponent> selectedEntities, vector cursorWorldPosition, int flags, int param = -1)
	{
		SCR_ArsenalComponent arsenal = GetArsenal(hoveredEntity);
		if (arsenal)
			TFP_ArsenalEditorMenu.OpenForEditor(arsenal);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ArsenalComponent GetArsenal(SCR_EditableEntityComponent editableEntity)
	{
		if (!editableEntity || !editableEntity.GetOwner())
			return null;

		return SCR_ArsenalComponent.FindArsenalComponent(editableEntity.GetOwner());
	}
}
