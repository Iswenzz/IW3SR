#pragma once
#include "Game/Base.hpp"

namespace IW3SR
{
	struct PatchZone
	{
		std::string Name;
		std::string File;
		std::filesystem::path Path;
	};

	struct ModZone
	{
		std::string_view Name;
		uint64_t Loaded; // Write time of the mod's file it was loaded from, zero for the stock one.
	};

	class GZones
	{
	public:
		static void Inject(std::vector<XZoneInfo>& zones);
		static void Shutdown();

		static std::filesystem::path Root();
		static bool LoadImage(GfxImage* image);
		static int FileSize(const char* name, int size);
		static bool LoadLoadscreen(const char* map);
		static bool OpenModZone(const char* name, HANDLE* handle, int* type);
		static void PatchWorldVertices();

	private:
		static inline dvar_s* Enabled = nullptr;
		static inline dvar_s* Reload = nullptr;
		static inline bool ReloadPending = false;
		static inline Hook<HANDLE STDCALL(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)> Redirect;

		static inline std::array<ModZone, 4> ModZones = { { { "common_mp", 0 }, { "localized_common_mp", 0 },
			{ "code_post_gfx_mp", 0 }, { "localized_code_post_gfx_mp", 0 } } };

		static inline std::vector<PatchZone> Layer;
		static inline bool Discovered = false;

		static void Discover();
		static void PatchFileSize();
		static void PatchUsermapSearch();
		static void PatchGameDirRestart();
		static void PatchModZones();
		static void PatchMapLoad();
		static void VidRestart();
		static void DownloadRestart();
		static void ComRestart();
		static void DownloadsComplete();
		static void Collect();
		static void LoadWorldVertices();
		static bool Resolvable(const PatchZone& zone);
		static ModZone* FindModZone(std::string_view name);
		static std::string ModZonePath(const ModZone& zone);
		static const PatchZone* Match(std::string_view path);

		static HANDLE STDCALL OpenFile(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
			DWORD creation, DWORD flags, HANDLE templ);
	};
}
