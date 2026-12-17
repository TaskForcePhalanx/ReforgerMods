//------------------------------------------------------------------------------------------------
//! How an arsenal entity behaves with TFP_Arsenal loaded
enum TFP_EArsenalMode
{
	VANILLA = 0,	//!< Untouched vanilla arsenal (default)
	FULL = 1,		//!< TFP arsenal with every item of the catalog
	WHITELIST = 2	//!< TFP arsenal with only the items the Game Master selected
}

//------------------------------------------------------------------------------------------------
//! Adds the TFP arsenal configuration (mode + whitelist) to every vanilla arsenal.
//! The configuration is set by the Game Master (see TFP_ArsenalEditContextAction), stored on the
//! server and replicated to all clients (also to players joining later via RplSave/RplLoad).
modded class SCR_ArsenalComponent
{
	protected TFP_EArsenalMode m_eTFP_Mode = TFP_EArsenalMode.VANILLA;

	//! Bitmask over TFP_ArsenalCatalog indices (bit set = item allowed). Only used in WHITELIST mode.
	protected ref array<int> m_aTFP_Whitelist = {};

	//! Catalog checksum of the server, used to detect clients with a different mod set
	protected int m_iTFP_CatalogChecksum;

	protected ref ScriptInvokerVoid m_TFP_OnConfigChanged;

	//------------------------------------------------------------------------------------------------
	TFP_EArsenalMode TFP_GetMode()
	{
		return m_eTFP_Mode;
	}

	//------------------------------------------------------------------------------------------------
	bool TFP_IsEnabled()
	{
		return m_eTFP_Mode != TFP_EArsenalMode.VANILLA;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] outMask Copy of the whitelist bitmask
	void TFP_GetWhitelist(notnull out array<int> outMask)
	{
		outMask.Copy(m_aTFP_Whitelist);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the catalog item with this index may be taken from this arsenal
	bool TFP_IsItemAllowed(int catalogIndex)
	{
		if (catalogIndex < 0)
			return false;

		switch (m_eTFP_Mode)
		{
			case TFP_EArsenalMode.FULL:
				return true;

			case TFP_EArsenalMode.WHITELIST:
				return TFP_ArsenalMask.IsSet(m_aTFP_Whitelist, catalogIndex);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the local catalog matches the one of the server
	bool TFP_IsCatalogInSync()
	{
		TFP_ArsenalCatalog catalog = TFP_ArsenalCatalog.GetInstance();
		return catalog && (m_iTFP_CatalogChecksum == 0 || catalog.GetChecksum() == m_iTFP_CatalogChecksum);
	}

	//------------------------------------------------------------------------------------------------
	//! Invoked on server and clients whenever mode or whitelist changed
	ScriptInvokerVoid TFP_GetOnConfigChanged()
	{
		if (!m_TFP_OnConfigChanged)
			m_TFP_OnConfigChanged = new ScriptInvokerVoid();

		return m_TFP_OnConfigChanged;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. Set mode and whitelist and replicate it to everybody.
	void TFP_SetConfig_S(TFP_EArsenalMode mode, notnull array<int> whitelist)
	{
		if (!Replication.IsServer())
			return;

		int checksum;
		TFP_ArsenalCatalog catalog = TFP_ArsenalCatalog.GetInstance();
		if (catalog)
			checksum = catalog.GetChecksum();

		RpcDo_TFP_SetConfig(mode, whitelist, checksum);
		Rpc(RpcDo_TFP_SetConfig, mode, whitelist, checksum);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RpcDo_TFP_SetConfig(int mode, array<int> whitelist, int checksum)
	{
		m_eTFP_Mode = mode;
		m_iTFP_CatalogChecksum = checksum;

		m_aTFP_Whitelist.Clear();
		if (whitelist)
			m_aTFP_Whitelist.Copy(whitelist);

		if (!TFP_IsCatalogInSync())
			Print("[TFP_Arsenal] Arsenal item catalog differs from the server (different mods loaded?). Whitelist may show wrong items.", LogLevel.WARNING);

		if (m_TFP_OnConfigChanged)
			m_TFP_OnConfigChanged.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	override bool RplSave(ScriptBitWriter writer)
	{
		if (!super.RplSave(writer))
			return false;

		writer.WriteInt(m_eTFP_Mode);
		writer.WriteInt(m_iTFP_CatalogChecksum);
		writer.WriteInt(m_aTFP_Whitelist.Count());
		foreach (int bits : m_aTFP_Whitelist)
		{
			writer.WriteInt(bits);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		if (!super.RplLoad(reader))
			return false;

		int mode, checksum, count;
		reader.ReadInt(mode);
		reader.ReadInt(checksum);
		reader.ReadInt(count);

		array<int> whitelist = {};
		for (int i = 0; i < count; i++)
		{
			int bits;
			reader.ReadInt(bits);
			whitelist.Insert(bits);
		}

		RpcDo_TFP_SetConfig(mode, whitelist, checksum);
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Helpers for whitelist bitmasks (array of 32 bit ints)
class TFP_ArsenalMask
{
	//------------------------------------------------------------------------------------------------
	static bool IsSet(notnull array<int> mask, int index)
	{
		int word = index / 32;
		if (!mask.IsIndexValid(word))
			return false;

		return (mask[word] & (1 << (index % 32))) != 0;
	}

	//------------------------------------------------------------------------------------------------
	static void Set(notnull array<int> mask, int index, bool value)
	{
		if (index < 0)
			return;

		int word = index / 32;
		while (mask.Count() <= word)
		{
			mask.Insert(0);
		}

		int bit = 1 << (index % 32);
		if (value)
			mask[word] = mask[word] | bit;
		else
			mask[word] = mask[word] & ~bit;
	}

	//------------------------------------------------------------------------------------------------
	static int CountSet(notnull array<int> mask, int maxIndex)
	{
		int count;
		for (int i = 0; i < maxIndex; i++)
		{
			if (IsSet(mask, i))
				count++;
		}

		return count;
	}
}
