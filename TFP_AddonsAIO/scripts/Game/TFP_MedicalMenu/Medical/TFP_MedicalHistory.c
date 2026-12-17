//------------------------------------------------------------------------------------------------
//! One line of the treatment history of a patient
class TFP_MedicalHistoryEntry
{
	int m_iTickMs;          //!< Server: System.GetTickCount() when it happened. Client: when the entry was received
	int m_iAgeAtReceiveSec; //!< Client only: age of the entry in seconds when it was received
	string m_sMedic;
	string m_sText;

	//------------------------------------------------------------------------------------------------
	//! Client: how long ago it happened, in seconds
	int GetClientAgeSec()
	{
		return m_iAgeAtReceiveSec + (System.GetTickCount() - m_iTickMs) / 1000;
	}
}

//------------------------------------------------------------------------------------------------
//! ACE3 style treatment history ("who did what to the patient, and when").
//!
//! The server records what happens (items applied, CPR, revive) per patient.
//! A medic's client asks for the history of the patient shown in the medical menu
//! (SCR_PlayerController.TFP_RequestHistory) and gets the lines back with their age in seconds.
//! History is kept in memory only, it is gone after a server restart.
class TFP_MedicalHistory
{
	protected static const int MAX_ENTRIES_PER_PATIENT = 40;
	protected static const int MAX_PATIENTS = 200;
	protected static const int MAX_SENT_ENTRIES = 15;

	//! Server: history per patient
	protected static ref map<RplId, ref array<ref TFP_MedicalHistoryEntry>> s_mServerHistory = new map<RplId, ref array<ref TFP_MedicalHistoryEntry>>();

	//! Client: last received history (for the patient of the currently open menu)
	protected static ref array<ref TFP_MedicalHistoryEntry> s_aClientEntries = {};
	protected static RplId s_ClientPatientId = RplId.Invalid();

	//------------------------------------------------------------------------------------------------
	//! Server: name of the player controlling the character, or "AI"
	static string GetActorName(IEntity character)
	{
		if (!character)
			return "Unknown";

		int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(character);
		if (playerId > 0)
			return GetGame().GetPlayerManager().GetPlayerName(playerId);

		return "AI";
	}

	//------------------------------------------------------------------------------------------------
	//! Server: record something that happened to the patient
	static void Add(IEntity patient, string medicName, string text)
	{
		if (!Replication.IsServer() || !patient)
			return;

		RplId id = Replication.FindItemId(patient);
		if (!id.IsValid())
			return;

		array<ref TFP_MedicalHistoryEntry> list;
		if (!s_mServerHistory.Find(id, list))
		{
			// Keep memory bounded on long running servers
			if (s_mServerHistory.Count() >= MAX_PATIENTS)
				s_mServerHistory.Clear();

			list = {};
			s_mServerHistory.Insert(id, list);
		}

		TFP_MedicalHistoryEntry entry = new TFP_MedicalHistoryEntry();
		entry.m_iTickMs = System.GetTickCount();
		entry.m_sMedic = medicName;
		entry.m_sText = text;
		list.Insert(entry);

		if (list.Count() > MAX_ENTRIES_PER_PATIENT)
			list.RemoveOrdered(0);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: history of a patient as text for the RPC, newest first, one line per entry: "ageSec|medic|text"
	static string Serialize(RplId patientId)
	{
		array<ref TFP_MedicalHistoryEntry> list;
		if (!s_mServerHistory.Find(patientId, list))
			return "";

		string result;
		int now = System.GetTickCount();
		int sent;
		for (int i = list.Count() - 1; i >= 0 && sent < MAX_SENT_ENTRIES; i--)
		{
			TFP_MedicalHistoryEntry entry = list[i];
			if (sent > 0)
				result += "\n";

			result += ((now - entry.m_iTickMs) / 1000).ToString() + "|" + Sanitize(entry.m_sMedic) + "|" + Sanitize(entry.m_sText);
			sent++;
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static string Sanitize(string text)
	{
		text.Replace("|", "/");
		text.Replace("\n", " ");
		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: store the history received from the server
	static void SetClientData(RplId patientId, string data)
	{
		s_ClientPatientId = patientId;
		s_aClientEntries.Clear();

		array<string> rows = {};
		data.Split("\n", rows, true);
		int now = System.GetTickCount();
		foreach (string row : rows)
		{
			array<string> fields = {};
			row.Split("|", fields, false);
			if (fields.Count() < 3)
				continue;

			TFP_MedicalHistoryEntry entry = new TFP_MedicalHistoryEntry();
			entry.m_iTickMs = now;
			entry.m_iAgeAtReceiveSec = fields[0].ToInt();
			entry.m_sMedic = fields[1];
			entry.m_sText = fields[2];
			s_aClientEntries.Insert(entry);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Client: history of the given patient (newest first), empty when nothing was received yet
	static array<ref TFP_MedicalHistoryEntry> GetClientEntries(IEntity patient)
	{
		if (!patient || Replication.FindItemId(patient) != s_ClientPatientId)
			return {};

		return s_aClientEntries;
	}

	//------------------------------------------------------------------------------------------------
	static void ClearClientData()
	{
		s_aClientEntries.Clear();
		s_ClientPatientId = RplId.Invalid();
	}

	//------------------------------------------------------------------------------------------------
	static string FormatAge(int seconds)
	{
		if (seconds < 0)
			seconds = 0;

		int minutes = seconds / 60;
		int secs = seconds % 60;
		string secText = secs.ToString();
		if (secs < 10)
			secText = "0" + secText;

		return minutes.ToString() + ":" + secText;
	}

	//------------------------------------------------------------------------------------------------
	static string BodyPartFromBandagingPart(int part)
	{
		switch (part)
		{
			case EBandagingAnimationBodyParts.UpperHead:
			case EBandagingAnimationBodyParts.LowerHead: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.HEAD);
			case EBandagingAnimationBodyParts.UpperTorso: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.UPPERTORSO);
			case EBandagingAnimationBodyParts.LowerTorso: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.LOWERTORSO);
			case EBandagingAnimationBodyParts.LeftHand: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.LEFTARM);
			case EBandagingAnimationBodyParts.RightHand: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.RIGHTARM);
			case EBandagingAnimationBodyParts.LeftLeg: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.LEFTLEG);
			case EBandagingAnimationBodyParts.RightLeg: return TFP_MedicalMenuUtils.GetBodyPartName(ECharacterHitZoneGroup.RIGHTLEG);
		}

		return "";
	}
}
