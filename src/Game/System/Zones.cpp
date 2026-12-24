#include "Zones.hpp"

#include "Game/System/Assets.hpp"
#include "Game/System/Dvar.hpp"
#include "Game/System/Patch.hpp"

#include "Engine/Core/IO/Zip.hpp"

namespace IW3SR
{
	// DB_LoadXZone copies at most eight named zones out of a batch and silently drops the rest.
	constexpr size_t MaxBatchZones = 8;
	constexpr size_t MaxLayerZones = 4;

	// XZONE_MOD would be the obvious flag, but the engine frees mod zones every time fs_game
	// changes, which is exactly when a patch layer has to stay put.
	constexpr int LayerFlags = XZONE_COMMON;

	// Keeps a stray fastfile dropped in the folder from shadowing a retail zone by name.
	constexpr std::string_view LayerPrefix = "iw3sr";

	// Where CoD4x downloads its own patch zone to; under CoD4x that loader is the one serving it.
	constexpr std::string_view CoD4XZonePath = "CallofDuty4MW/zone";

	// FS_CompareFFs measures every fastfile the server references with DB_FileSize, and the sizes are
	// what sv_referencedFFCheckSums actually carries. DB_FileSize only ever builds
	// <install>/zone/<language>/<name>.ff, but CoD4x keeps its own zones a level up - so on an
	// extended server cod4x_patchv2 measures zero, and CL_InitDownloads drops the connection with
	// "cod4x_patchv2.ff is different from the server". CoD4x replaces the same call
	// (CoD4x_Client_pub/src/sys_patch.c:1112).
	//   005039d1: e8 6a 7f f8 ff   call 0x48b940
	constexpr uintptr_t FileSizeSite = 0x5039D1;
	constexpr uintptr_t FileSizeTarget = 0x48B940;

	// DB_TryLoadXFile only reaches the helper that opens <basepath>/usermaps/<map>/<name>.ff when
	// fs_game names a mod, so with no mod loaded a usermap is looked for in zone/<language> alone and
	// nowhere else. The branch that skips the helper:
	//   0048a9d8: 74 21   je 0x48a9fb
	constexpr uintptr_t UsermapBranch = 0x48A9D8;
	constexpr uint16_t UsermapBranchStock = 0x2174; // je +0x21, little endian

	// CL_DownloadsComplete runs a whole vid_restart when fs_game changed, destroying the window only so
	// the fastfiles reload with the new mod.ff. The call, and the Com_Restart the function makes once
	// CL_ShutdownAll has the renderer down and before CL_InitRenderer registers everything again:
	//   0046aa77: e8 04 f7 ff ff   call 0x46a180
	//   0046aaa8: e8 13 5a 09 00   call 0x5004c0
	constexpr uintptr_t VidRestartSite = 0x46AA77;
	constexpr uintptr_t ComRestartSite = 0x46AAA8;

	// The other vid_restart in CL_DownloadsComplete, straight after the FS_Restart that follows every
	// downloaded file. It is the window vanishing and coming back mid download:
	//   0046a94e: e8 bd 43 0f 00   call 0x55ed10   (FS_Restart)
	//   0046a956: e8 25 f8 ff ff   call 0x46a180   (CL_Vid_Restart_f)
	constexpr uintptr_t DownloadRestartSite = 0x46A956;

	// DB_TryLoadXFile's one call to the helper that looks in the mod folder, which takes nothing but
	// "mod" from it:
	//   0048a9e6: e8 b5 fd ff ff   call 0x48a7a0
	constexpr uintptr_t OpenModSite = 0x48A9E6;

	// CL_DownloadsComplete with every file in, ahead of its test of cls.gameDirChanged:
	//   0046a9a8: e8 93 5d 09 00   call 0x500740   (Com_SyncThreads)
	constexpr uintptr_t DownloadsCompleteSite = 0x46A9A8;

	// CL_SetupForNewServerMap loads the next map's loading screen before the gamestate has said whether
	// that map is even on disk, then names it to the UI. For a map still to be downloaded the connect
	// screen draws a loading screen that does not exist:
	//   0047060c: e8 ef a1 ff ff   call 0x46a800   (LoadMapLoadscreen, eax = map)
	//   00470611: 53               push ebx        (gametype)
	//   00470612: 8b f7            mov esi,edi     (map)
	//   00470614: e8 d7 3c 0d 00   call 0x5442f0   (UI_SetMap)
	//   00470619: 83 c4 04         add esp,0x4
	constexpr uintptr_t NewMapLoadscreenSite = 0x47060C;
	constexpr uintptr_t NewMapSetMapSite = 0x470611;
	constexpr int NewMapSetMapSize = 11;

	// CL_DownloadsComplete's own loading screen, once the files are in:
	//   0046aa88: e8 73 fd ff ff   call 0x46a800
	constexpr uintptr_t MapLoadscreenSite = 0x46AA88;

	// Load_GfxWorld's one call to Load_GfxWorldVertexData, which takes nothing and reads the stream
	// globals alone:
	//   004875fc: e8 af de ff ff   call 0x4854b0
	constexpr uintptr_t WorldVerticesSite = 0x4875FC;
	constexpr uintptr_t WorldVerticesTarget = 0x4854B0;
	constexpr uintptr_t StreamPosIndexAddress = 0x10F93E4; // g_streamPosIndex
	constexpr uintptr_t StreamZoneMemAddress = 0x104417C;  // g_streamZoneMem
	constexpr unsigned int LargeBlock = 5;				   // XFILE_BLOCK_LARGE

	constexpr uintptr_t GameDirChangedAddress = 0xC5B69C; // cls.gameDirChanged
	constexpr uintptr_t WaitingForServerAddress = 0x8F4CDC; // g_waitingForServer
	constexpr uintptr_t MapNameAddress = 0xCAE6158;			// g_mapname, set by UI_SetMap
	constexpr uintptr_t ModFastFileAddress = 0xCC9D13C;		// gfxCfg.modFastFileName
	constexpr uintptr_t InUpdateFrameAddress = 0xD5EC422;	// set around every SCR_UpdateScreen

	constexpr uintptr_t GameDirVarAddress = 0xCB199A4;		// fs_gameDirVar
	constexpr uintptr_t ServerRunningAddress = 0x1435D60;	// com_sv_running
	constexpr uintptr_t ReferencedCountAddress = 0xCB1DCC4; // fs_numServerReferencedFFs
	constexpr uintptr_t ReferencedNamesAddress = 0xCB1BAC0; // fs_serverReferencedFFNames
	constexpr int MaxReferencedZones = 32;

	constexpr int ModZoneType = 1; // XZone's folder: 0 zone, 1 fs_game, 2 usermaps

	static Function<void()> Com_SyncThreads = 0x500740;
	static Function<const char*()> Sys_DefaultInstallPath = 0x572CE0;

	constexpr int SndKeepReverb = 1; // SND_StopSounds flag, what CL_Vid_Restart_f passes (0x46a280)

	// Runs on every CreateFileA in the process, and the names are ASCII, so no locale-aware tolower.
	static constexpr char Lower(char value)
	{
		return value >= 'A' && value <= 'Z' ? static_cast<char>(value + ('a' - 'A')) : value;
	}

	static bool EqualsNoCase(std::string_view left, std::string_view right)
	{
		return std::ranges::equal(left, right, [](char a, char b) { return Lower(a) == Lower(b); });
	}

	static bool SamePath(std::string_view left, std::string_view right)
	{
		const auto fold = [](char value) { return value == '\\' ? '/' : Lower(value); };

		return std::ranges::equal(left, right, {}, fold, fold);
	}

	static uint64_t WriteTime(const std::string& path)
	{
		WIN32_FILE_ATTRIBUTE_DATA data = {};
		if (path.empty() || !GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data))
			return 0;

		return static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32 | data.ftLastWriteTime.dwLowDateTime;
	}

	// Whether the server lists the fastfile, in sv_referencedFFNames.
	static bool IsReferenced(std::string_view zone)
	{
		const auto names = reinterpret_cast<const char* const*>(ReferencedNamesAddress);
		const int count = std::min(Memory::Get<int>(ReferencedCountAddress), MaxReferencedZones);

		for (int i = 0; i < count; i++)
		{
			if (names[i] && SamePath(names[i], zone))
				return true;
		}
		return false;
	}

	static bool HasLayerPrefix(std::string_view name)
	{
		return name.size() >= LayerPrefix.size() && EqualsNoCase(name.substr(0, LayerPrefix.size()), LayerPrefix);
	}

	// Discovery is deferred to the first batch: it is loaded from inside R_Init, before anything in
	// IW3SR that runs off the renderer has been initialized.
	void GZones::Inject(std::vector<XZoneInfo>& zones)
	{
		if (!Discovered)
		{
			Discovered = true;
			Discover();
		}
		if (Layer.empty())
			return;

		// Ride the batch that outlives a map, the one bringing in common_mp: a map or mod batch would take the
		// layer back down on the next load. That batch only comes again once everything was unloaded (a
		// vid_restart, a mod change), so the layer goes back in with it every time.
		const bool common = std::ranges::any_of(zones,
			[](const XZoneInfo& zone) { return zone.name && (zone.allocFlags & XZONE_COMMON); });

		if (!common)
			return;

		size_t used = static_cast<size_t>(
			std::ranges::count_if(zones, [](const XZoneInfo& zone) { return zone.name != nullptr; }));

		for (const PatchZone& zone : Layer)
		{
			if (used >= MaxBatchZones)
			{
				Com_PrintMessage(CON_CHANNEL_FILES,
					std::format("^3No room left in the boot batch for zone '{}'.\n", zone.Name).c_str(), 0);
				break;
			}
			zones.push_back({ zone.Name.c_str(), LayerFlags, 0 });
			used++;

			Com_PrintMessage(CON_CHANNEL_FILES, std::format("Mounting IW3SR zone '{}'\n", zone.Path.string()).c_str(),
				0);
		}
	}

	void GZones::Shutdown()
	{
		Redirect.Remove();
	}

	std::filesystem::path GZones::Root()
	{
		return Environment::Initialized ? Environment::Path(Directory::App) / "Zone" : std::filesystem::path();
	}

	// The layer's images come from the IWDs in IW3SR/Zone, opened here rather than mounted into the game's file
	// system, where a pure server skips every IWD it does not list. Only names with the layer's prefix are served,
	// so this never stands in for a stock image.
	bool GZones::LoadImage(GfxImage* image)
	{
		if (!image->name || !HasLayerPrefix(image->name))
			return false;

		const std::string entry = std::format("images/{}.iwi", image->name);
		std::vector<uint8_t> data;

		std::error_code ec;
		for (const auto& file : std::filesystem::directory_iterator(Root(), ec))
		{
			if (!EqualsNoCase(file.path().extension().string(), ".iwd"))
				continue;

			data = Zip::Read(file.path(), entry).Data;
			if (!data.empty())
				break;
		}

		GfxImageFileHeader header{};
		if (data.size() < sizeof(header))
			return false;
		std::memcpy(&header, data.data(), sizeof(header));

		if (std::string_view(header.tag, 3) != "IWi" || header.version != 6
			|| header.fileSizeForPicmip[0] != static_cast<int>(data.size()))
		{
			Log::WriteLine(Channel::Warning, "Image '{}' in IW3SR/Zone/images is not a version 6 .iwi.", image->name);
			return false;
		}

		// The data runs from the smallest mip up, so all of it is the full resolution.
		image->noPicmip = true;
		image->picmip.platform[0] = image->picmip.platform[1] = 0;
		Image_LoadFromData(image, &header, data.data() + sizeof(header));

		return image->texture.basemap != nullptr;
	}

	// Runs behind the engine's own lookup and only ever turns a zero into a real size, so a zone the
	// engine already found keeps whatever it found and a stock session is untouched - a retail server
	// never references a name that is not already under zone/<language>.
	int GZones::FileSize(const char* name, int size)
	try
	{
		// One the mod folder lacks has to be downloaded, whatever sits under that name elsewhere.
		if (size || !name || !*name || FindModZone(name))
			return size;

		const std::string file = std::string(name) + ".ff";

		const auto measure = [](const std::filesystem::path& candidate) -> int
		{
			std::error_code ec;
			const uintmax_t bytes = std::filesystem::file_size(candidate, ec);

			return !ec && bytes <= INT_MAX ? static_cast<int>(bytes) : 0;
		};

		for (const char* name : { "fs_savepath", "fs_homepath", "fs_basepath" })
		{
			const dvar_s* path = Dvar::Find(name);
			if (!path || !path->current.string)
				continue;

			if (const int bytes = measure(std::filesystem::path(path->current.string) / "zone" / file))
				return bytes;
		}

		// Where the updater writes, for the case where neither client registered fs_savepath.
		char local[MAX_PATH] = {};
		if (GetEnvironmentVariableA("LOCALAPPDATA", local, MAX_PATH))
			return measure(std::filesystem::path(local) / CoD4XZonePath / file);

		return 0;
	}
	// A name with bytes the system's code page has no character for cannot become a path.
	catch (const std::system_error&)
	{
		return 0;
	}

	// Refused unless the call still goes where stock 1.7 sends it, so a binary another mod already
	// sits on is left alone rather than redirected twice.
	void GZones::PatchFileSize()
	{
		if (Patch::UseCoD4X)
			return;
		if (Memory::Get<uint8_t>(FileSizeSite) != 0xE8
			|| FileSizeSite + 5 + Memory::Get<int32_t>(FileSizeSite + 1) != FileSizeTarget)
			return;

		Memory::CALL(FileSizeSite, ASM_LOAD(DB_FileSize_h));
	}

	// The helper the branch skips tries the mod fastfile first and the usermap second, and it reads
	// fs_game for the mod path alone - so letting it run with no mod set costs one failed open of
	// <basepath>/mod.ff on the zones that are not usermaps, and finds the ones that are.
	void GZones::PatchUsermapSearch()
	{
		if (Patch::UseCoD4X)
			return;
		if (Memory::Get<uint16_t>(UsermapBranch) != UsermapBranchStock)
		{
			Log::WriteLine(Channel::Error, "The usermap branch at {:X} is not stock 1.7.", UsermapBranch);
			return;
		}
		Memory::NOP(UsermapBranch, 2);
	}

	// The way CoD4x avoids the restart (CoD4x_Client_pub/src/cl_main.c:5683-5696): leave the window
	// alone and swap the fastfiles once the renderer is down.
	void GZones::PatchGameDirRestart()
	{
		if (Patch::UseCoD4X)
			return;

		Memory::CALL(VidRestartSite, reinterpret_cast<uintptr_t>(&GZones::VidRestart));
		Memory::CALL(ComRestartSite, reinterpret_cast<uintptr_t>(&GZones::ComRestart));
		Memory::CALL(DownloadRestartSite, reinterpret_cast<uintptr_t>(&GZones::DownloadRestart));
	}

	// A mod's own common_mp, code_post_gfx_mp and their localized halves load instead of the stock ones, as
	// CoD4X does it (CoD4x_Client_pub/src/xassets.c:576).
	void GZones::PatchModZones()
	{
		if (Patch::UseCoD4X)
			return;

		Memory::CALL(OpenModSite, ASM_LOAD(DB_OpenModXFile_h));
		Memory::CALL(DownloadsCompleteSite, reinterpret_cast<uintptr_t>(&GZones::DownloadsComplete));
	}

	ModZone* GZones::FindModZone(std::string_view name)
	{
		const auto zone =
			std::ranges::find_if(ModZones, [name](const ModZone& zone) { return EqualsNoCase(zone.Name, name); });

		return zone != ModZones.end() ? &*zone : nullptr;
	}

	// Empty when it has to be the stock file: no mod, or a server that does not list the mod's. A demo has no
	// list of its own, only what the last server left behind.
	std::string GZones::ModZonePath(const ModZone& zone)
	{
		const dvar_s* game = Memory::Get<dvar_s*>(GameDirVarAddress);
		if (!game || !game->current.string || !*game->current.string)
			return {};

		const std::string name = std::format("{}/{}", game->current.string, zone.Name);
		if (client_ui->connectionState >= CA_CONNECTED && !clc.demoplaying && !IsReferenced(name))
			return {};

		return std::format("{}/{}.ff", Sys_DefaultInstallPath(), name);
	}

	// On the loader thread. False sends the zone on to retail's own search, which ends at the stock file.
	bool GZones::OpenModZone(const char* name, HANDLE* handle, int* type)
	{
		ModZone* zone = FindModZone(name);
		if (!zone)
			return false;

		const std::string path = ModZonePath(*zone);
		zone->Loaded = WriteTime(path);
		if (!zone->Loaded)
			return false;

		const HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
			FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			zone->Loaded = 0;
			return false;
		}
		*handle = file;
		*type = ModZoneType;

		Com_PrintMessage(CON_CHANNEL_FILES, std::format("Loading the mod's own fastfile '{}'\n", path).c_str(), 0);
		return true;
	}

	// Retail only reloads the fastfiles when fs_game changed, and two servers can run the same mod with and
	// without these files. CoD4X reloads on every connect instead (cl_main.c:5690). A listen server never
	// gets to the reload, and would leave the flag set for the next connect.
	void GZones::DownloadsComplete()
	{
		Com_SyncThreads();

		const dvar_s* hosting = Memory::Get<dvar_s*>(ServerRunningAddress);
		if (hosting && hosting->current.enabled)
			return;

		if (std::ranges::any_of(ModZones,
				[](const ModZone& zone) { return WriteTime(ModZonePath(zone)) != zone.Loaded; }))
			Memory::Set<int>(GameDirChangedAddress, 1);
	}

	// IzFF's linker keeps a world past 128 MB of vertices in block 5, which no stock zone sizes, so a
	// zone that sizes it is one of those, and the stream moves there for the array alone. SR-Server
	// does the same. Applied under CoD4x too: it leaves the zone loader as retail has it.
	void GZones::PatchWorldVertices()
	{
		if (Memory::Get<uint8_t>(WorldVerticesSite) != 0xE8
			|| WorldVerticesSite + 5 + Memory::Get<int32_t>(WorldVerticesSite + 1) != WorldVerticesTarget)
			return;

		Memory::CALL(WorldVerticesSite, reinterpret_cast<uintptr_t>(&GZones::LoadWorldVertices));
	}

	void GZones::LoadWorldVertices()
	{
		const XZoneMemory* zone = Memory::Get<XZoneMemory*>(StreamZoneMemAddress);
		const bool large = zone && zone->blocks[LargeBlock].size;
		const unsigned int previous = Memory::Get<unsigned int>(StreamPosIndexAddress);

		if (large)
			DB_SetStreamIndex(LargeBlock);
		Load_GfxWorldVertexData();
		if (large)
			DB_SetStreamIndex(previous);
	}

	// CoD4X's map change (cl_main.c:9448) leaves the UI with no map, so a download runs over a black
	// connect screen. Kept here for a map that is already on disk, which is most of them.
	void GZones::PatchMapLoad()
	{
		if (Patch::UseCoD4X)
			return;

		Memory::NOP(NewMapSetMapSite, NewMapSetMapSize);
		Memory::CALL(NewMapLoadscreenSite, ASM_LOAD(SetupForNewServerMap_h));
		Memory::CALL(MapLoadscreenSite, ASM_LOAD(LoadMapLoadscreen_h));
	}

	// CoD4X's LoadMapLoadscreen (cl_main.c:9268). Retail loads the zone blind, and a missing one leaves
	// the connect screen drawing a material that was never registered.
	bool GZones::LoadLoadscreen(const char* map)
	{
		if (!map || !*map || !Assets::ZoneExists(std::string(map) + "_load"))
			return false;

		// The UI was just told there is no map, which the render thread's loading frames would draw: a 640x480
		// black box on a wide screen. They go through SCR_UpdateScreen, which skips while one is marked running.
		const uint8_t updating = Memory::Get<uint8_t>(InUpdateFrameAddress);
		Memory::Set<uint8_t>(InUpdateFrameAddress, 1);
		LoadMapLoadscreen(map);
		Memory::Set<uint8_t>(InUpdateFrameAddress, updating);
		return true;
	}

	// CoD4X drops this vid_restart (cl_main.c:5640-5658). The FS_Restart before it has already mounted
	// the new files, and the map load that follows reloads the fastfiles in place for anything that
	// only a restart would otherwise have picked up, a downloaded mod.ff included.
	void GZones::DownloadRestart()
	{
		if (Reload && !Reload->current.enabled)
		{
			CL_Vid_Restart_f();
			return;
		}
		// The restart cleared it, and the map load only brings its loading screen in when it is clear.
		Memory::Set<uint8_t>(WaitingForServerAddress, 0);
		ReloadPending = true;
	}

	void GZones::VidRestart()
	{
		if (Reload && !Reload->current.enabled)
		{
			CL_Vid_Restart_f();
			return;
		}
		// Both are cleared by the restart itself, and the loading screen it would bring back depends
		// on the second.
		Memory::Set<int>(GameDirChangedAddress, 0);
		Memory::Set<uint8_t>(WaitingForServerAddress, 0);
		ReloadPending = true;
	}

	void GZones::ComRestart()
	{
		Com_Restart();

		if (!ReloadPending)
			return;
		ReloadPending = false;

		SND_StopSounds(SndKeepReverb);
		R_SyncRenderThread();
		DB_ShutdownXAssets();

		// The mod fastfile is picked into gfxCfg when the renderer is configured, which only the
		// restart would have done again for the new fs_game.
		Memory::Set<const char*>(ModFastFileAddress, DB_ModFileExists() ? "mod" : nullptr);

		DB_LoadXZoneFromGfxConfig();

		// Unloading everything took the loading screen's zone with it.
		LoadLoadscreen(reinterpret_cast<const char*>(MapNameAddress));

		Com_PrintMessage(CON_CHANNEL_FILES, "Reloaded the fastfiles in place.\n", 0);
	}

	void GZones::Discover()
	{
		// Independent of the layer below: this is what lets an extended server's own zones be
		// measured at all, and it has to happen even with sr_zones off.
		PatchFileSize();
		PatchUsermapSearch();
		PatchGameDirRestart();
		PatchModZones();
		PatchMapLoad();

		// Registered here rather than at renderer init, where the first batch is already loading.
		// The anchor dvar covers the table not being up yet: a hook must not take the boot down.
		if (Dvar::Find("fs_basepath"))
		{
			Enabled = Dvar::RegisterBool("sr_zones", DVAR_SAVED,
				"Mount the fastfiles in IW3SR/Zone on top of the retail zones", true);
			Reload = Dvar::RegisterBool("sr_mod_reload", DVAR_SAVED,
				"Reload the fastfiles in place when joining a server that runs another mod, instead of a video "
				"restart that recreates the window",
				true);
		}
		if (Enabled && !Enabled->current.enabled)
			return;

		Collect();
		if (Layer.empty())
			return;

		// CoD4x replaces the zone open path, but for any zone that is not one of its own it still ends in a
		// CreateFileA (DB_OpenCommonXZoneFile, CoD4x_Client_pub/src/xassets.c:616), so the redirect serves both.
		const HMODULE kernel = GetModuleHandleA("kernel32.dll");
		const FARPROC target = kernel ? GetProcAddress(kernel, "CreateFileA") : nullptr;

		if (target)
		{
			Redirect.Callback = reinterpret_cast<uint64_t>(&GZones::OpenFile);
			Redirect.Update(reinterpret_cast<uintptr_t>(target));
		}

		// Without the redirect the engine only looks in its own zone folder, and a zone it cannot
		// reach aborts the load with a missing zone error.
		if (!Redirect.IsEnabled)
			std::erase_if(Layer, [](const PatchZone& zone) { return !Resolvable(zone); });
	}

	void GZones::Collect()
	{
		const std::filesystem::path root = Root();

		std::error_code ec;
		if (root.empty() || !std::filesystem::is_directory(root, ec))
			return;

		std::vector<std::filesystem::path> files;

		for (const auto& entry : std::filesystem::directory_iterator(root, ec))
		{
			const std::filesystem::path& path = entry.path();

			if (!entry.is_regular_file(ec) || !EqualsNoCase(path.extension().string(), ".ff"))
				continue;

			const std::string stem = path.stem().string();
			if (!HasLayerPrefix(stem))
				continue;

			files.push_back(path);
		}
		std::ranges::sort(files, [](const std::filesystem::path& left, const std::filesystem::path& right)
			{ return left.native() < right.native(); });

		for (const std::filesystem::path& file : files)
		{
			if (Layer.size() >= MaxLayerZones)
			{
				Com_PrintMessage(CON_CHANNEL_FILES,
					std::format("^3IW3SR/Zone holds more than {} fastfiles, the rest are ignored.\n", MaxLayerZones)
						.c_str(),
					0);
				break;
			}
			Layer.push_back({ file.stem().string(), file.filename().string(), file });
		}
	}

	bool GZones::Resolvable(const PatchZone& zone)
	{
		if (DB_FileExists(zone.Name.c_str(), DB_PATH_ZONE) || DB_FileExists(zone.Name.c_str(), DB_PATH_MAIN))
			return true;

		char local[MAX_PATH] = {};
		if (!GetEnvironmentVariableA("LOCALAPPDATA", local, MAX_PATH))
			return false;

		std::error_code ec;
		if (std::filesystem::exists(std::filesystem::path(local) / CoD4XZonePath / zone.File, ec))
			return true;

		Com_PrintMessage(CON_CHANNEL_FILES,
			std::format("^3Zone '{}' cannot be reached from IW3SR/Zone here, copy it to %LOCALAPPDATA%/{}.\n",
				zone.File, CoD4XZonePath)
				.c_str(),
			0);
		return false;
	}

	const PatchZone* GZones::Match(std::string_view path)
	{
		if (path.size() < 4 || !EqualsNoCase(path.substr(path.size() - 3), ".ff"))
			return nullptr;

		const size_t separator = path.find_last_of("/\\");
		const std::string_view file = separator == std::string_view::npos ? path : path.substr(separator + 1);

		for (const PatchZone& zone : Layer)
		{
			if (EqualsNoCase(file, zone.File))
				return &zone;
		}
		return nullptr;
	}

	// Only the path is swapped: the access, sharing and overlapped flags the caller picked are what
	// the loader needs back.
	HANDLE GZones::OpenFile(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation,
		DWORD flags, HANDLE templ)
	{
		const PatchZone* zone = path ? Match(path) : nullptr;

		if (!zone)
			return Redirect(path, access, share, security, creation, flags, templ);

		return CreateFileW(zone->Path.c_str(), access, share, security, creation, flags, templ);
	}
}
