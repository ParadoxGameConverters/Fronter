#include "ModCopier.h"
#include "Log.h"
#include "ModInstaller.h"
#include "PlaysetManager.h"

wxDEFINE_EVENT(wxEVT_COPIERDONE, wxCommandEvent);

void* ModCopier::Entry()
{
	Log(LogLevel::Notice) << "Mod Copying Started.";

	wxCommandEvent evt(wxEVT_COPIERDONE);
	const auto mod = copyConvertedMod(*configuration);
	if (!mod)
	{
		evt.SetInt(0);
		m_pParent->AddPendingEvent(evt);
		return nullptr;
	}

	// The mod folder sits in game's documents folder. That's where the launcher keeps its database, or EU5 its playsets.json.
	const auto gameDocsDirectory = mod->modFolder.parent_path().parent_path();
	const auto playsetName = configuration->getName() + ": " + mod->targetName;
	const auto dbPath = PlaysetManager::getLastUpdatedLauncherDbPath(gameDocsDirectory);
	if (PlaysetManager::targetsEU5(configuration->getName(), configuration->getTargetGame()))
	{
		Log(LogLevel::Notice) << "Enabling Playset, please hold.";
		PlaysetManager::registerEU5Playset(gameDocsDirectory / "playsets.json", playsetName, *mod, configuration->getOverwritePlayset());
	}
	else if (dbPath.empty())
	{
		Log(LogLevel::Info) << "Launcher's database not found or this game doesn't have a launcher.";
		Log(LogLevel::Notice) << "All done. Have fun! -- Paradox Game Converters Team";
	}
	else
	{
		Log(LogLevel::Notice) << "Enabling Playset, please hold.";
		PlaysetManager::registerPlayset(dbPath, playsetName, *mod, configuration->getOverwritePlayset());
	}

	evt.SetInt(1);
	m_pParent->AddPendingEvent(evt);
	return nullptr;
}
