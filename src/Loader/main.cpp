#include <windows.h>
#include <filesystem>
#include <string>

static std::filesystem::path ExePath()
{
	wchar_t exe[MAX_PATH] = { 0 };
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	return exe;
}

static bool IsGameProcess()
{
	return _wcsicmp(ExePath().filename().c_str(), L"iw3mp.exe") == 0;
}

// IW3SR's addresses are those of the 1.7 build. Any other exe, such as Steam's 2018 one, crashes on the
// first of them.
static bool IsSupportedGame()
{
	const auto base = reinterpret_cast<const BYTE *>(GetModuleHandle(nullptr));
	const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
	return nt->FileHeader.TimeDateStamp == 0x4859A219;
}

// From its own thread: a message box under the loader lock can deadlock the game.
static DWORD WINAPI WarnUnsupported(LPVOID)
{
	MessageBox(nullptr,
		"This iw3mp.exe is not the Call of Duty 4 1.7 build IW3SR works with, so the game starts without "
		"IW3SR.\n\nInstall CoD4X, which brings the 1.7 iw3mp.exe, or replace iw3mp.exe with the 1.7 one.",
		"IW3SR", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
	return 0;
}

static DWORD WINAPI WarnNotLoaded(LPVOID error)
{
	const std::string text = "IW3SR could not be loaded (error " + std::to_string(reinterpret_cast<uintptr_t>(error))
		+ "), so the game starts without it.\n\nA file is missing from the iw3sr\\Bin folder or blocked, often by an "
		  "antivirus. Install IW3SR again.";
	MessageBox(nullptr, text.c_str(), "IW3SR", MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
	return 0;
}

static void Warn(LPTHREAD_START_ROUTINE warning, DWORD error = 0)
{
	if (const HANDLE thread = CreateThread(nullptr, 0, warning, reinterpret_cast<LPVOID>(error), 0, nullptr))
		CloseHandle(thread);
}

static HMODULE RealLibrary()
{
	static HMODULE library = []
	{
		char system32[MAX_PATH] = { 0 };
		GetSystemDirectory(system32, MAX_PATH);
		return LoadLibrary((std::filesystem::path(system32) / "ddraw.dll").string().c_str());
	}();
	return library;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved)
{
	static HMODULE module = nullptr;

	switch (dwReason)
	{
	case DLL_PROCESS_ATTACH:
	{
		DisableThreadLibraryCalls(hModule);
		if (!IsGameProcess())
			return TRUE;
		if (!IsSupportedGame())
		{
			Warn(WarnUnsupported);
			return TRUE;
		}

		const auto bin = ExePath().parent_path() / "iw3sr" / "Bin";
		SetDllDirectoryW(bin.c_str());
		module = LoadLibraryW((bin / "IW3SR.dll").c_str());
		if (!module)
			Warn(WarnNotLoaded, GetLastError());
		break;
	}
	case DLL_PROCESS_DETACH:
		if (!lpReserved && module)
			FreeLibrary(module);
		break;
	}
	return TRUE;
}

#define PROXY(CallingConv, ReturnType, FuncName, Params, Args)                   \
	__declspec(dllexport) ReturnType CallingConv _##FuncName Params              \
	{                                                                            \
		static auto address = GetProcAddress(RealLibrary(), #FuncName);          \
		if (!address)                                                            \
			return E_FAIL;                                                       \
		return reinterpret_cast<ReturnType(CallingConv *) Params>(address) Args; \
	}

// clang-format off
PROXY(WINAPI, HRESULT, DirectDrawCreateEx,
	(GUID *lpGUID, LPVOID *lplpDD, REFIID iid, IUnknown *pUnkOuter),
	(lpGUID, lplpDD, iid, pUnkOuter))

PROXY(WINAPI, HRESULT, DirectDrawEnumerateExA,
	(LPVOID lpCallback, LPVOID lpContext, DWORD dwFlags),
	(lpCallback, lpContext, dwFlags))
// clang-format on
