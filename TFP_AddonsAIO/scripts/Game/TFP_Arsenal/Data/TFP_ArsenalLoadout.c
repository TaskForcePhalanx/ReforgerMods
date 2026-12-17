//------------------------------------------------------------------------------------------------
//! A loadout is a list of text lines (so it can be sent through RPCs and stored in a text file):
//!   E|<prefab>                      clothing or weapon the character wears/carries
//!   A|<weapon prefab>|<attachment>  attachment on the weapon with that prefab
//!   C|<U/V/B>|<prefab>|<count>      content of the uniform / vest / backpack
class TFP_ArsenalLoadout
{
	static const int MAX_LINES = 300;
	static const int MAX_LINE_LENGTH = 400;
	static const int MAX_NAME_LENGTH = 40;

	int m_iId;						//!< Only set for shared loadouts (server id)
	string m_sName;
	string m_sAuthor;
	int m_iAuthorPlayerId = -1;
	ref array<string> m_aLines = {};

	//------------------------------------------------------------------------------------------------
	//! Remove characters that would break the line based formats
	static string SanitizeName(string name)
	{
		string result;
		for (int i = 0, length = name.Length(); i < length; i++)
		{
			string ch = name.Get(i);
			if (ch == "|" || ch == "@" || ch == "\n" || ch == "\r" || ch == "\t")
				continue;

			result += ch;
		}

		result.TrimInPlace();
		if (result.Length() > MAX_NAME_LENGTH)
			result = result.Substring(0, MAX_NAME_LENGTH);

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if every line has a known format (used for everything that comes from a client or a file)
	static bool Validate(array<string> lines)
	{
		if (!lines || lines.IsEmpty() || lines.Count() > MAX_LINES)
			return false;

		foreach (string line : lines)
		{
			if (line.Length() > MAX_LINE_LENGTH)
				return false;

			array<string> parts = {};
			line.Split("|", parts, false);
			if (parts.IsEmpty())
				return false;

			string type = parts[0];
			if (type == "E")
			{
				if (parts.Count() != 2)
					return false;
			}
			else if (type == "A")
			{
				if (parts.Count() != 3)
					return false;
			}
			else if (type == "C")
			{
				if (parts.Count() != 4 || TFP_ArsenalGear.GetContainerFromKey(parts[1]) < 0)
					return false;

				int itemCount = parts[3].ToInt();
				if (itemCount < 1 || itemCount > 99)
					return false;
			}
			else
			{
				return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Read what the character currently wears and carries (works on the local player and on the server)
	static TFP_ArsenalLoadout Capture(IEntity character, string name)
	{
		if (!character)
			return null;

		TFP_ArsenalLoadout loadout = new TFP_ArsenalLoadout();
		loadout.m_sName = SanitizeName(name);

		// Clothing
		array<typename> areas = {LoadoutHeadCoverArea, LoadoutJacketArea, LoadoutPantsArea, LoadoutVestArea, LoadoutBackpackArea, LoadoutBootsArea, LoadoutHandwearSlotArea};
		foreach (typename area : areas)
		{
			ResourceName prefab = TFP_ArsenalGear.GetPrefab(TFP_ArsenalGear.GetCloth(character, area));
			if (!prefab.IsEmpty())
				loadout.m_aLines.Insert("E|" + prefab);
		}

		// Weapons and their attachments
		array<IEntity> weapons = {};
		TFP_ArsenalGear.GetWeapons(character, weapons);
		foreach (IEntity weapon : weapons)
		{
			ResourceName weaponPrefab = TFP_ArsenalGear.GetPrefab(weapon);
			if (weaponPrefab.IsEmpty())
				continue;

			loadout.m_aLines.Insert("E|" + weaponPrefab);

			array<ref TFP_ArsenalAttachmentSlot> slots = {};
			TFP_ArsenalGear.GetAttachmentSlots(weapon, slots);
			foreach (TFP_ArsenalAttachmentSlot slot : slots)
			{
				ResourceName attachment = TFP_ArsenalGear.GetPrefab(slot.m_Attached);
				if (!attachment.IsEmpty())
					loadout.m_aLines.Insert("A|" + weaponPrefab + "|" + attachment);
			}
		}

		// Container contents
		map<ResourceName, int> counts = new map<ResourceName, int>();
		for (int container = TFP_EArsenalContainer.UNIFORM; container <= TFP_EArsenalContainer.BACKPACK; container++)
		{
			if (!TFP_ArsenalGear.GetContainerEntity(character, container))
				continue;

			TFP_ArsenalGear.CountContainerItems(character, container, counts);
			string key = TFP_ArsenalGear.GetContainerKey(container);
			foreach (ResourceName prefab, int count : counts)
			{
				int clamped = Math.Min(count, 99);
				loadout.m_aLines.Insert("C|" + key + "|" + prefab + "|" + clamped.ToString());
			}

			// An empty but worn container still has to be cleared when the loadout is loaded
			if (counts.IsEmpty())
				loadout.m_aLines.Insert("C|" + key + "||1");
		}

		return loadout;
	}

	//------------------------------------------------------------------------------------------------
	//! \return number of item entries (clothing, weapons, attachments, container items)
	int CountItems()
	{
		int count;
		foreach (string line : m_aLines)
		{
			if (!line.StartsWith("C|"))
			{
				count++;
				continue;
			}

			array<string> parts = {};
			line.Split("|", parts, false);
			if (parts.Count() == 4 && !parts[2].IsEmpty())
				count += parts[3].ToInt();
		}

		return count;
	}
}

//------------------------------------------------------------------------------------------------
//! Loadouts of the local player, kept in a text file in the profile folder.
//! File format: a line "@name" starts a loadout, the following lines are its entries.
class TFP_ArsenalLoadoutStore
{
	protected static const string DIRECTORY = "$profile:TFP_Arsenal";
	protected static const string FILE_PATH = "$profile:TFP_Arsenal/loadouts.txt";
	protected static const int MAX_LOADOUTS = 100;

	//------------------------------------------------------------------------------------------------
	static void Load(notnull out array<ref TFP_ArsenalLoadout> loadouts)
	{
		loadouts.Clear();
		if (!FileIO.FileExists(FILE_PATH))
			return;

		FileHandle file = FileIO.OpenFile(FILE_PATH, FileMode.READ);
		if (!file)
			return;

		TFP_ArsenalLoadout current;
		string line;
		while (!file.IsEOF())
		{
			file.ReadLine(line);
			if (line.IsEmpty())
				continue;

			if (line.StartsWith("@"))
			{
				current = new TFP_ArsenalLoadout();
				current.m_sName = TFP_ArsenalLoadout.SanitizeName(line.Substring(1, line.Length() - 1));
				loadouts.Insert(current);
				continue;
			}

			if (current)
				current.m_aLines.Insert(line);
		}

		file.Close();

		// Drop damaged entries
		for (int i = loadouts.Count() - 1; i >= 0; i--)
		{
			if (loadouts[i].m_sName.IsEmpty() || !TFP_ArsenalLoadout.Validate(loadouts[i].m_aLines))
				loadouts.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool Save(notnull array<ref TFP_ArsenalLoadout> loadouts)
	{
		FileIO.MakeDirectory(DIRECTORY);

		FileHandle file = FileIO.OpenFile(FILE_PATH, FileMode.WRITE);
		if (!file)
			return false;

		foreach (TFP_ArsenalLoadout loadout : loadouts)
		{
			file.WriteLine("@" + loadout.m_sName);
			foreach (string line : loadout.m_aLines)
			{
				file.WriteLine(line);
			}
		}

		file.Close();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Add or overwrite the loadout with the same name
	static bool Add(TFP_ArsenalLoadout loadout)
	{
		if (!loadout || loadout.m_sName.IsEmpty())
			return false;

		array<ref TFP_ArsenalLoadout> loadouts = {};
		Load(loadouts);

		bool replaced;
		for (int i = 0; i < loadouts.Count(); i++)
		{
			if (loadouts[i].m_sName == loadout.m_sName)
			{
				loadouts.Set(i, loadout);
				replaced = true;
				break;
			}
		}

		if (!replaced)
		{
			if (loadouts.Count() >= MAX_LOADOUTS)
				return false;

			loadouts.Insert(loadout);
		}

		return Save(loadouts);
	}

	//------------------------------------------------------------------------------------------------
	static bool Delete(string name)
	{
		array<ref TFP_ArsenalLoadout> loadouts = {};
		Load(loadouts);

		for (int i = 0; i < loadouts.Count(); i++)
		{
			if (loadouts[i].m_sName == name)
			{
				loadouts.Remove(i);
				return Save(loadouts);
			}
		}

		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! Loadouts that players shared with everybody on the server.
//! The server keeps them in memory (they are gone after a server restart), clients keep a copy.
class TFP_SharedLoadouts
{
	static const int MAX_SHARED = 100;

	protected static ref array<ref TFP_ArsenalLoadout> s_aServer = {};
	protected static int s_iNextId = 1;

	protected static ref array<ref TFP_ArsenalLoadout> s_aClient = {};
	protected static ref ScriptInvokerVoid s_OnClientChanged;

	//------------------------------------------------------------------------------------------------
	//! Server: store a shared loadout. \return false if rejected
	static bool Add_S(string author, int authorPlayerId, string name, array<string> lines)
	{
		name = TFP_ArsenalLoadout.SanitizeName(name);
		if (name.IsEmpty() || !TFP_ArsenalLoadout.Validate(lines))
			return false;

		// Same author + same name replaces the old version
		for (int i = 0; i < s_aServer.Count(); i++)
		{
			TFP_ArsenalLoadout existing = s_aServer[i];
			if (existing.m_iAuthorPlayerId == authorPlayerId && existing.m_sName == name)
			{
				s_aServer.Remove(i);
				break;
			}
		}

		if (s_aServer.Count() >= MAX_SHARED)
			s_aServer.Remove(0);

		TFP_ArsenalLoadout loadout = new TFP_ArsenalLoadout();
		loadout.m_iId = s_iNextId++;
		loadout.m_sName = name;
		loadout.m_sAuthor = author;
		loadout.m_iAuthorPlayerId = authorPlayerId;
		loadout.m_aLines.Copy(lines);
		s_aServer.Insert(loadout);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static array<ref TFP_ArsenalLoadout> GetServerList()
	{
		return s_aServer;
	}

	//------------------------------------------------------------------------------------------------
	static TFP_ArsenalLoadout FindServer(int id)
	{
		foreach (TFP_ArsenalLoadout loadout : s_aServer)
		{
			if (loadout.m_iId == id)
				return loadout;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void Remove_S(int id)
	{
		for (int i = 0; i < s_aServer.Count(); i++)
		{
			if (s_aServer[i].m_iId == id)
			{
				s_aServer.Remove(i);
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the server is about to send the whole list
	static void ClientBegin()
	{
		s_aClient.Clear();
	}

	//------------------------------------------------------------------------------------------------
	static void ClientAdd(TFP_ArsenalLoadout loadout)
	{
		s_aClient.Insert(loadout);
	}

	//------------------------------------------------------------------------------------------------
	static void ClientEnd()
	{
		if (s_OnClientChanged)
			s_OnClientChanged.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	static array<ref TFP_ArsenalLoadout> GetClientList()
	{
		return s_aClient;
	}

	//------------------------------------------------------------------------------------------------
	static ScriptInvokerVoid GetOnClientChanged()
	{
		if (!s_OnClientChanged)
			s_OnClientChanged = new ScriptInvokerVoid();

		return s_OnClientChanged;
	}
}
