#include "Hooks.hpp"

#include "Game/Renderer/Ghost.hpp"
#include "Game/Renderer/Modules/Modules.hpp"
#include "Game/Renderer/Portal/Portal.hpp"
#include "Game/Renderer/Renderer.hpp"
#include "Game/Renderer/Shadows.hpp"
#include "Game/Renderer/VR/Body.hpp"
#include "Game/Renderer/VR/VR.hpp"

#include "Game/System/Assets.hpp"
#include "Game/System/Channel.hpp"
#include "Game/System/Client.hpp"
#include "Game/System/Collision.hpp"
#include "Game/System/CoD4X.hpp"
#include "Game/System/Colors.hpp"
#include "Game/System/Console.hpp"
#include "Game/System/Demo.hpp"
#include "Game/System/Download.hpp"
#include "Game/System/Huffman.hpp"
#include "Game/System/Mouse.hpp"
#include "Game/System/PMem.hpp"
#include "Game/System/Patch.hpp"
#include "Game/System/Profile.hpp"
#include "Game/System/Protocol.hpp"
#include "Game/System/Server.hpp"
#include "Game/System/System.hpp"
#include "Game/System/Timestep.hpp"
#include "Game/System/Voice.hpp"
#include "Game/System/Zones.hpp"

#include <cstddef>

// clang-format off
namespace IW3SR
{
	Hook<HWND STDCALL(DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName,
		DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
		HINSTANCE hInstance, LPVOID lpParam)>
		CreateWindowExA_h(CreateWindowExA, GSystem::CreateMainWindow);

	Hook<void(int localClientNum, int controllerIndex)>
		Cbuf_ExecuteInternal_h(0x4F9280, Timestep::ExecuteCommands);

	Hook<void(int localClientNum, int controllerIndex, char* command)>
		Cmd_ExecuteSingleCommand_h(0x4F9AB0, GSystem::ExecuteSingleCommand);

	Hook<void(ConChannel channel, const char* msg, int type)>
		Com_PrintMessage_h(0x4FCA50, GConsole::Write);

	Hook<void(int localClientNum)>
		CG_CalcViewValues_h(0x451990, GVR::CalcViewValues);

	Hook<void()>
		CG_CalculateFPS_h(0x42B6B0, GRenderer::CalculateFPS);

	Hook<void(int localClientNum)>
		CG_DrawCrosshair_h(0x4311A0, GRenderer::Draw2D);

	Hook<void(int localClientNum)>
		CG_PredictPlayerState_Internal_h(0x447260, Client::Predict);

	Hook<void()>
		CG_RegisterItems_h(0x454BA0, Assets::RegisterItems);

	Hook<void(const char** weapons, int weaponCount)>
		CG_RegisterWeapons_h(0x458E20, Assets::RegisterWeapons);

	Hook<void(int localClientNum)>
		CG_Respawn_h(0x445FA0, ASM_LOAD(CG_Respawn_h));

	Hook<void(int localClientNum)>
		CL_InitCGame_h(0x45BEF0, Client::Initialize);

	Hook<void(XZoneInfo* zoneInfo, unsigned int zoneCount, int sync)>
		DB_LoadXAssets_h(0x48A2B0, Assets::LoadXAssets);

	Hook<void(int localClientNum)>
		CL_Shutdown_h(0x46FDF0, ASM_LOAD(CL_Shutdown_h));

	Hook<void()>
		Dvar_Shutdown_h(0x56B7D0, Dvar::Shutdown);

	Hook<void()>
		Sys_Quit_h(0x576B70, GSystem::Quit);

	Hook<void()>
		CL_Connect_h(0x471050, Client::Connect);

	Hook<void(netadr_t from, void* msg)>
		CL_ConnectionlessPacket_h(0x46C0D0, ASM_LOAD(CL_ConnectionlessPacket_h));

	Hook<void(netadr_t from)>
		CL_PacketEvent_h(0x46C320, ASM_LOAD(CL_PacketEvent_h));

	Hook<void(CoD4XNetadr* from, msg_t* msg)>
		CL_PacketEventCoD4X_h(uintptr_t(0), GChannel::CoD4XPacketEvent);

	Hook<void(const char* remoteName)>
		CL_BeginDownload_h(0x46AB00, ASM_LOAD(CL_BeginDownload_h));

	Hook<void(int localClientNum, msg_t* msg)>
		CL_ParseGamestate_h(0x473CE0, GProtocol::ParseGamestateHook);

	Hook<void()>
		CL_SystemInfoChanged_h(0x473AB0, GProtocol::SystemInfoChanged);

	Hook<void(int localClientNum)>
		CL_Disconnect_h(0x4696B0, Client::Disconnect);

	Hook<void(int localClientNum)>
		CL_ReadDemoMessage_h(0x4690C0, Demo::ReadMessage);

	Hook<void FASTCALL(int localClientNum)>
		CL_CreateNewCommands_h(0x463E00, Timestep::CreateNewCommands);

	Hook<void(usercmd_s* cmd)>
		CL_FinishMove_h(0x463A60, PMove::FinishMove);

	Hook<void FASTCALL(int localClientNum, int key)>
		Message_Key_h(0x467600, GSystem::MessageKey);

	Hook<int()>
		G_GetFreeCorpseSlot_h(0x4C9770, GServer::GetFreeCorpseSlot);

	Hook<void*(int type, const char* name)>
		DB_FindXAssetHeader_h(0x489570, Assets::FindXAssetHeader);

	Hook<bool(GfxImage* image, void* reader)>
		Image_LoadFromFile_h(0x642380, Assets::LoadImageFromFile);

	Hook<HRESULT STDCALL(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* pPresentationParameters)>
		IDirect3DDevice9_Reset_h(GRenderer::Reset);

	Hook<void STDCALL(IDirect3DDevice9* device)>
		IDirect3DDevice9_EndScene_h(GRenderer::Frame);

	Hook<HMODULE STDCALL(LPCSTR lpLibFileName)>
		LoadLibraryA_h(LoadLibraryA, GSystem::LoadDLL);

	Hook<HMODULE STDCALL(LPCWSTR lpLibFileName)>
		LoadLibraryW_h(LoadLibraryW, GSystem::LoadDLLW);

	Hook<HMODULE STDCALL(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags)>
		LoadLibraryExW_h(LoadLibraryExW, GSystem::LoadDLLExW);

	Hook<LRESULT CALLBACK(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)>
		MainWndProc_h(0x57BB20, GSystem::MainWndProc);

	Hook<void()>
		IN_Frame_h(0x576100, GMouse::InputFrame);

	Hook<void STDCALL(int tickRate)>
		PbServerProcessEvents_h(0x5C13C0, GSystem::MainLoop);

	Hook<void(pmove_t* pm, pml_t* pml)>
		PM_WalkMove_h(0x40F7A0, PMove::WalkMove);

	Hook<void(pmove_t* pm, pml_t* pml)>
		PM_AirMove_h(0x40F680, PMove::AirMove);

	Hook<void(pmove_t* pm, pml_t* pml)>
		PM_GroundTrace_h(0x410660, PMove::GroundTrace);

	Hook<void(playerState_s* ps, pml_t* pml)>
		PM_CrashLand_h(0x40FFB0, ASM_LOAD(PM_CrashLand_h));

	Hook<void(pmove_t* pm, pml_t* pml)>
		PM_Weapon_h(0x41A470, ASM_LOAD(PM_Weapon_h));

	Hook<void(pmove_t* pm)>
		PmoveSingle_h(0x4143A0, PMove::PmoveSingle);

	Hook<int(const char* localName, const char* remoteName)>
		DL_BeginDownload_h(0x500AE0, GDownload::BeginDownload);

	Hook<void()>
		Com_InitDvars_h(0x4FEA80, GPMem::InitDvars);

	Hook<void()>
		FS_RegisterDvars_h(0x55E390, Profile::RegisterDvars);

	Hook<char(saveStatData_t*, const char*)>
		LiveStorage_DecodeStatsData_h(0x579540, Profile::DecodeStats);

	Hook<void()>
		RB_LookupColor_h(0x613790, ASM_LOAD(RB_LookupColor_h));

	Hook<void(GfxWindowParms* parms)>
		R_SetWndParms_h(0x5F4B10, ASM_LOAD(R_SetWndParms_h));

	Hook<void(const refdef_s* refdef)>
		R_RenderScene_h(0x5FAF00, ASM_LOAD(R_RenderScene_h));

	Hook<void(int localClientNum)>
		CG_Draw2D_h(0x42F590, ASM_LOAD(CG_Draw2D_h));

	Hook<void()>
		RB_Draw3D_h(0x6155B0, GVR::Draw3D);

	Hook<void(GfxViewInfo* viewInfo)>
		RB_ViewCommands_h(0x64B637, ASM_LOAD(RB_ViewCommands_h));

	Hook<bool(DObj_s* obj)>
		CG_UpdateViewModelPose_h(0x455895, ASM_LOAD(CG_UpdateViewModelPose_h));

	Hook<bool(DObj_s* obj, const cpose_t* pose, int entnum)>
		R_AddDObjToScene_h(0x5F7B60, ASM_LOAD(R_AddDObjToScene_h));

	Hook<void(const GfxViewInfo* viewInfo)>
		R_AddAllSceneEntSurfacesCamera_h(0x607800, GGhost::SceneSurfaces);

	Hook<bool()>
		CG_Player_h(0x4453B0, ASM_LOAD(CG_Player_h));

	Hook<void(int x, int y)>
		UI_MouseEvent_h(0x549470, GVR::MouseEvent);

	Hook<HRESULT STDCALL(IDirect3DDevice9* device, D3DRENDERSTATETYPE state, DWORD value)>
		IDirect3DDevice9_SetRenderState_h(GVR::SetRenderState);

	Hook<HRESULT STDCALL(IDirect3DDevice9* device, UINT swapChain, UINT index, D3DBACKBUFFER_TYPE type,
		IDirect3DSurface9** surface)>
		IDirect3DDevice9_GetBackBuffer_h(GVR::GetBackBuffer);

	Hook<HRESULT STDCALL(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
		D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** device)>
		IDirect3D9_CreateDevice_h(GVR::CreateDevice);

	Function<void(const refdef_s* refdef)>
		R_RenderScene_Original = ASM_LOAD(R_RenderScene_Original);

	Function<void(int localClientNum)>
		CG_Draw2D_Original = ASM_LOAD(CG_Draw2D_Original);

	Hook<void(const char** text, int maxChars, Font_s* font, float x, float y, float xScale, float yScale, float rotation,
		int style, const vec4& color)>
		R_AddCmdDrawText_h(0x5F6B00, ASM_LOAD(R_AddCmdDrawText_h));

	Hook<void(const char* text, int maxChars, Font_s* font, float x, float y, float xScale, float yScale, float rotation,
		const vec4& color, int style, const vec4& glowColor, Material* fxMaterial, Material* fxMaterialGlow,
		int fxBirthTime, int fxLetterTime, int fxDecayStartTime, int fxDecayDuration)>
		R_AddCmdDrawTextWithEffects_h(0x5F6D30, GRenderer::AddCmdDrawTextWithEffects);

	Hook<void()>
		R_Init_h(0x5F4EE0, GRenderer::Initialize);

	Hook<void(int window)>
		R_Shutdown_h(0x5F4F90, GRenderer::Shutdown);

	Hook<void(void* cmds)>
		RB_ExecuteRenderCommandsLoop_h(0x6156EC, ASM_LOAD(RB_ExecuteRenderCommandsLoop_h));

	Hook<void(GfxCmdBufInput* cmd, GfxViewInfo* viewInfo, GfxCmdBufSourceState* src, GfxCmdBufState* buf)>
		RB_EndSceneRendering_h(0x6496EC, GRenderer::Draw3D);

	Hook<void()>
		RB_LitSceneDrawn_h(0x64B2DD, ASM_LOAD(RB_LitSceneDrawn_h));

	Hook<void()>
		R_BeginFrame_h(0x5F75A0, GRenderer::BeginFrame);

	Hook<void()>
		R_EndFrame_h(0x5F7680, GRenderer::EndFrame);

	Hook<void()>
		SND_UpdateLoopingSounds_h(0x5C4C60, GRenderer::UpdateLoopingSounds);

	Hook<void(GfxViewInfo* viewInfo)>
		R_ChooseShadowedLights_h(0x5FBC60, GShadows::ChooseShadowedLights);

	Hook<void(unsigned int threadContext)>
		CM_InitThreadData_h(0x4ED880, GCollision::InitThreadData);

	Hook<void(int localClientNum, itemDef_s *item, const char **args)>
		Script_ScriptMenuResponse_h(0x54DD90, GSystem::ScriptMenuResponse);

	Hook<void()>
		UI_VersionNumber_h(0x543410, GRenderer::DrawVersion);

	Hook<int(char *dest, size_t size, const char *fmt, va_list va)>
		Vsnprintf_h(0x6706F5, GSystem::Vsnprintf);

	Hook<void()>
		XAssetsInitStdCount_h(GCoD4X::ReallocXAssetPools);
}
// clang-format on
namespace IW3SR
{
	using namespace asmjit;

	ASM_FUNCTION(CL_Shutdown_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, -0x04)); // (eax) localClientNum
		a.call(Client::Shutdown);
		a.add(x86::esp, 0x04);

		a.popad();
		a.pop(x86::ebp);
		a.jmp(ASM_TRAMPOLINE(CL_Shutdown_h));
	}

	ASM_FUNCTION(CL_ConnectionlessPacket_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, -0x04)); // (eax) msg
		a.lea(x86::eax, x86::dword_ptr(x86::ebp, 0x08));
		a.push(x86::eax); // from
		a.call(GProtocol::Inspect);
		a.add(x86::esp, 0x08);

		a.popad();
		a.pop(x86::ebp);
		a.jmp(ASM_TRAMPOLINE(CL_ConnectionlessPacket_h));
	}

	ASM_FUNCTION(CL_PacketEvent_h)
	{
		Label consumed = a.newLabel();

		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, -0x0C)); // (edx) time
		a.push(x86::dword_ptr(x86::ebp, -0x1C)); // (esi) msg
		a.lea(x86::eax, x86::dword_ptr(x86::ebp, 0x08));
		a.push(x86::eax); // from
		a.call(GChannel::PacketEvent);
		a.add(x86::esp, 0x0C);
		a.mov(x86::dword_ptr(x86::ebp, -0x04), x86::eax); // returned through popad's eax slot

		a.popad();
		a.pop(x86::ebp);

		a.test(x86::eax, x86::eax);
		a.jnz(consumed);
		a.jmp(ASM_TRAMPOLINE(CL_PacketEvent_h));

		a.bind(consumed);
		a.ret();
	}

	ASM_FUNCTION(CL_BeginDownload_h)
	{
		Label allowed = a.newLabel();

		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, 0x08));	 // remoteName
		a.push(x86::dword_ptr(x86::ebp, -0x04)); // (eax) localName
		a.call(GDownload::AllowBegin);
		a.add(x86::esp, 0x08);

		a.test(x86::eax, x86::eax);
		a.jnz(allowed);

		a.popad();
		a.pop(x86::ebp);
		a.ret();

		a.bind(allowed);
		a.popad();
		a.pop(x86::ebp);
		a.jmp(ASM_TRAMPOLINE(CL_BeginDownload_h));
	}

	ASM_FUNCTION(CG_Respawn_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.call(ASM_TRAMPOLINE(CG_Respawn_h));

		a.push(x86::dword_ptr(x86::ebp, -0x1C)); // (esi) localClientNum
		a.call(Client::Respawn);
		a.add(x86::esp, 0x04);

		a.popad();
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(PM_CrashLand_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, 0x08));	 // pml
		a.push(x86::dword_ptr(x86::ebp, -0x1C)); // (esi) ps
		a.call(PMove::CrashLand);
		a.add(x86::esp, 0x08);

		a.popad();
		a.pop(x86::ebp);
		a.jmp(ASM_TRAMPOLINE(PM_CrashLand_h));
	}

	ASM_FUNCTION(PM_Weapon_h)
	{
		a.push(x86::eax); // pml
		a.push(x86::ecx); // pm
		a.call(PMove::Weapon);
		a.add(x86::esp, 0x08);
		a.ret();
	}

	ASM_FUNCTION(R_AddCmdDrawText_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, -0x08)); // (ecx) color
		a.push(x86::dword_ptr(x86::ebp, 0x28));	 // style
		a.push(x86::dword_ptr(x86::ebp, 0x24));	 // rotation
		a.push(x86::dword_ptr(x86::ebp, 0x20));	 // yScale
		a.push(x86::dword_ptr(x86::ebp, 0x1C));	 // xScale
		a.push(x86::dword_ptr(x86::ebp, 0x18));	 // y
		a.push(x86::dword_ptr(x86::ebp, 0x14));	 // x
		a.push(x86::dword_ptr(x86::ebp, 0x10));	 // font
		a.push(x86::dword_ptr(x86::ebp, 0x0C));	 // maxChars
		a.lea(x86::eax, x86::dword_ptr(x86::ebp, 0x08));
		a.push(x86::eax); // text
		a.call(GRenderer::AddCmdDrawText);
		a.add(x86::esp, 0x28);

		a.popad();
		a.pop(x86::ebp);
		a.jmp(ASM_TRAMPOLINE(R_AddCmdDrawText_h));
	}

	ASM_FUNCTION(RB_LookupColor_h)
	{
		a.pushad();
		a.push(x86::edx);
		a.movzx(x86::eax, x86::cl);
		a.push(x86::eax);
		a.call(Colors::Lookup);
		a.add(x86::esp, 0x08);
		a.popad();
		a.ret();
	}

	ASM_FUNCTION(RB_ExecuteRenderCommandsLoop_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, -0x04)); // (eax) cmds
		a.call(GRenderer::ExecuteRenderCommandsLoop);
		a.add(x86::esp, 0x04);

		a.popad();
		a.pop(x86::ebp);
		a.jmp(ASM_TRAMPOLINE(RB_ExecuteRenderCommandsLoop_h));
	}

	ASM_FUNCTION(MSG_ReadBitsCompress_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);

		a.push(x86::dword_ptr(x86::ebp, 0x0C)); // readsize
		a.push(x86::dword_ptr(x86::ebp, 0x08)); // output
		a.push(x86::eax);						// input
		a.mov(x86::ecx, reinterpret_cast<uintptr_t>(&GHuffman::Decompress));
		a.call(x86::ecx);

		a.mov(x86::esp, x86::ebp);
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(ParseConfigClient_h)
	{
		a.lea(x86::eax, x86::dword_ptr(x86::esp, 0x10));
		a.pushad();
		a.push(x86::eax);
		a.call(GProtocol::ParseConfigClient);
		a.add(x86::esp, 0x04);
		a.popad();

		a.push(imm(0x474838));
		a.ret();
	}

	ASM_FUNCTION(CL_GetSnapshot_h)
	{
		Label empty = a.newLabel();

		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);

		a.push(x86::dword_ptr(x86::ebp, 0x0C)); // snapshot
		a.push(x86::dword_ptr(x86::ebp, 0x08)); // snapshotNumber
		a.mov(x86::edx, 0x45AB90);
		a.call(x86::edx);
		a.add(x86::esp, 0x08);

		a.test(x86::eax, x86::eax);
		a.jz(empty);

		a.pushad();
		a.push(x86::dword_ptr(x86::ebp, 0x0C));
		a.call(GProtocol::ApplySnapshotNames);
		a.add(x86::esp, 0x04);
		a.popad();

		a.bind(empty);
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(CL_ServerCommand_h)
	{
		a.mov(x86::byte_ptr(x86::esi, 0x3FF), imm(0));

		a.pushad();
		a.push(x86::esi);
		a.call(GProtocol::ServerCommand);
		a.add(x86::esp, 0x04);
		a.popad();

		a.ret();
	}

	ASM_FUNCTION(ExtendedHeader_h)
	{
		const uintptr_t fields[] = { 0xC84FE4, 0x914E1C, 0x914E20,
			reinterpret_cast<uintptr_t>(&ExtendedConfigDataSequence) };

		a.push(x86::ebx);
		a.push(x86::ebp);
		a.push(x86::esi);
		a.push(x86::edi);

		for (uintptr_t field : fields)
		{
			a.mov(x86::eax, x86::esi);
			a.mov(x86::edi, x86::dword_ptr(field));
			a.mov(x86::edx, 0x5054A0);
			a.call(x86::edx);
		}

		a.pop(x86::edi);
		a.pop(x86::esi);
		a.pop(x86::ebp);
		a.pop(x86::ebx);
		a.ret();
	}

	ASM_FUNCTION(ReadOriginFloat_h)
	{
		a.push(x86::eax);
		a.call(GProtocol::ReadOriginFloat);
		a.add(x86::esp, 0x04);
		a.ret();
	}

	ASM_FUNCTION(DB_FileSize_h)
	{
		a.push(x86::eax);						// the name, for the second call
		a.push(x86::dword_ptr(x86::esp, 0x08)); // the path kind, back where the original wants it
		a.mov(x86::edx, 0x48B940);
		a.call(x86::edx);
		a.add(x86::esp, 0x04);
		a.pop(x86::ecx); // the name again; the original may have clobbered it

		a.push(x86::eax); // the size it found, zero when it found nothing
		a.push(x86::ecx);
		a.call(GZones::FileSize);
		a.add(x86::esp, 0x08);
		a.ret();
	}

	// Retail's helper takes the zone name in eax, then where the handle and the folder it came from go.
	ASM_FUNCTION(DB_OpenModXFile_h)
	{
		Label done = a.newLabel();

		a.push(x86::eax);						// the name, for retail's own helper
		a.push(x86::dword_ptr(x86::esp, 0x0C)); // type
		a.push(x86::dword_ptr(x86::esp, 0x0C)); // handle
		a.push(x86::eax);
		a.call(GZones::OpenModZone);
		a.add(x86::esp, 0x0C);
		a.pop(x86::ecx);

		a.test(x86::al, x86::al);
		a.jnz(done);

		a.mov(x86::eax, x86::ecx);
		a.mov(x86::edx, 0x48A7A0);
		a.jmp(x86::edx);

		a.bind(done);
		a.ret();
	}

	// LoadMapLoadscreen takes the map in eax.
	ASM_FUNCTION(LoadMapLoadscreen_h)
	{
		a.pushad();
		a.push(x86::eax);
		a.call(GZones::LoadLoadscreen);
		a.add(x86::esp, 0x04);
		a.popad();
		a.ret();
	}

	// Stands in for CL_SetupForNewServerMap's loading screen and the UI_SetMap after it, reached with the
	// map in edi and the gametype in ebx. With no loading screen the UI keeps the empty map it was just
	// given, which is the black screen the download is drawn over.
	ASM_FUNCTION(SetupForNewServerMap_h)
	{
		Label done = a.newLabel();

		a.pushad();
		a.push(x86::edi);
		a.call(GZones::LoadLoadscreen);
		a.add(x86::esp, 0x04);
		a.mov(x86::dword_ptr(x86::esp, 0x1C), x86::eax); // popad's eax slot
		a.popad();

		a.test(x86::al, x86::al);
		a.jz(done);

		a.push(x86::ebx);
		a.mov(x86::esi, x86::edi);
		a.call(imm(0x5442F0));
		a.add(x86::esp, 0x04);

		a.bind(done);
		a.ret();
	}

	// Stands in for the block that turns the elapsed time into a divisor. Reached with the byte count
	// in ebp and the elapsed milliseconds in ecx, and the caller reads the answer out of edi.
	ASM_FUNCTION(DownloadRate_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::dword_ptr(x86::ebp, -0x08)); // (ecx) elapsed milliseconds
		a.push(x86::dword_ptr(x86::ebp, 0x00));	 // (ebp) bytes received so far
		a.call(GDownload::Rate);
		a.add(x86::esp, 0x08);

		// popad takes edi back off the frame it just built, so the answer has to go there rather than
		// into the register, which would not survive.
		a.mov(x86::dword_ptr(x86::ebp, -0x20), x86::eax);

		a.popad();
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(FrameWait_h)
	{
		a.pushad();
		a.call(Patch::FrameWait);
		a.popad();

		a.push(imm(0x500037));
		a.ret();
	}

	// cdecl (data, bytes) onto Client_SendVoiceData, which takes the data in eax and the size in esi.
	ASM_FUNCTION(Client_SendVoiceData_h)
	{
		a.push(x86::esi);
		a.mov(x86::eax, x86::dword_ptr(x86::esp, 0x08)); // data
		a.mov(x86::esi, x86::dword_ptr(x86::esp, 0x0C)); // bytes
		a.call(imm(0x46C800));
		a.pop(x86::esi);
		a.ret();
	}

	// The capture format's average byte rate, which retail shifts out of the channel count because 8192 is a
	// power of two. The cmp is the instruction the jump displaced, and its flags are still read afterwards.
	ASM_FUNCTION(CaptureByteRate_h)
	{
		a.imul(x86::ecx, x86::ecx, GVoice::CaptureBytesPerSecond);
		a.cmp(x86::dword_ptr(x86::esi), x86::ebx);
		a.push(imm(0x4ED63E));
		a.ret();
	}

	// cdecl (sample) onto DSound_Record, which takes the sample in esi.
	ASM_FUNCTION(DSound_Record_h)
	{
		a.push(x86::esi);
		a.mov(x86::esi, x86::dword_ptr(x86::esp, 0x08)); // sample
		a.call(imm(0x4ED610));
		a.pop(x86::esi);
		a.ret();
	}

	ASM_FUNCTION(DSound_UpdateSample_h)
	{
		a.pushad();
		a.mov(x86::esi, x86::dword_ptr(x86::esp, 0x24)); // sample
		a.mov(x86::eax, x86::dword_ptr(x86::esp, 0x2C)); // length
		a.push(x86::dword_ptr(x86::esp, 0x28));			 // data
		a.call(imm(0x4ECC40));
		a.add(x86::esp, 0x04);
		a.popad();
		a.ret();
	}
	// R_SetWndParms takes its parameters in esi and leaves them there, so the headset's size is laid over
	// what r_mode chose once it returns, right before the window and the device are made from them.
	ASM_FUNCTION(R_SetWndParms_h)
	{
		a.pushad();
		a.call(GVR::Startup);
		a.popad();

		a.pushad();
		a.call(ASM_TRAMPOLINE(R_SetWndParms_h));
		a.push(x86::esi);
		a.call(GVR::WindowParms);
		a.add(x86::esp, 0x04);
		a.popad();
		a.ret();
	}

	// R_RenderScene and CG_Draw2D take their argument in eax.
	ASM_FUNCTION(R_RenderScene_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::eax); // refdef
		a.call(GVR::RenderScene);
		a.add(x86::esp, 0x04);

		a.popad();
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(R_RenderScene_Original)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.mov(x86::eax, x86::dword_ptr(x86::ebp, 0x08)); // refdef
		a.call(ASM_TRAMPOLINE(R_RenderScene_h));

		a.popad();
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(CG_Draw2D_h)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.push(x86::eax); // localClientNum
		a.call(GVR::Draw2D);
		a.add(x86::esp, 0x04);

		a.popad();
		a.pop(x86::ebp);
		a.ret();
	}

	ASM_FUNCTION(CG_Draw2D_Original)
	{
		a.push(x86::ebp);
		a.mov(x86::ebp, x86::esp);
		a.pushad();

		a.mov(x86::eax, x86::dword_ptr(x86::ebp, 0x08)); // localClientNum
		a.call(ASM_TRAMPOLINE(CG_Draw2D_h));

		a.popad();
		a.pop(x86::ebp);
		a.ret();
	}

	// On the load of a view's own 2D command list, with the view in esi. Hooked there rather than on the
	// call that walks the list: PolyHook follows a call at the hook address and would detour the walk
	// itself, for every list in the frame.
	ASM_FUNCTION(RB_ViewCommands_h)
	{
		a.pushad();
		a.push(x86::esi); // viewInfo
		a.call(GVR::ViewCommands);
		a.add(x86::esp, 0x04);
		a.popad();
		a.jmp(ASM_TRAMPOLINE(RB_ViewCommands_h));
	}

	// Between the lit pass's decals and its sun, lights and emissive surfaces, with the scene target bound and the
	// view in edi.
	ASM_FUNCTION(RB_LitSceneDrawn_h)
	{
		a.pushad();
		a.push(x86::edi); // viewInfo
		a.call(GRenderer::DrawLit);
		a.add(x86::esp, 0x04);
		a.popad();
		a.jmp(ASM_TRAMPOLINE(RB_LitSceneDrawn_h));
	}

	// Past CG_UpdateViewModelPose's null check, so the trampoline carries no branch, with the model in eax
	// and cg.viewModelAxis about to become its pose. A pose GVR made itself skips to the function's end.
	ASM_FUNCTION(CG_UpdateViewModelPose_h)
	{
		Label original = a.newLabel();

		a.pushad();
		a.push(x86::eax); // obj
		a.call(GVR::ViewModelPose);
		a.add(x86::esp, 0x04);
		a.test(x86::al, x86::al);
		a.popad();
		a.jz(original);
		a.jmp(0x4558D8);

		a.bind(original);
		a.jmp(ASM_TRAMPOLINE(CG_UpdateViewModelPose_h));
	}

	// The model in ecx, its pose in eax, the entity it belongs to then its render flags first on the stack.
	// The caller pops the arguments, so a model kept out returns straight away.
	ASM_FUNCTION(R_AddDObjToScene_h)
	{
		Label skip = a.newLabel();

		a.pushad();
		a.lea(x86::edx, x86::dword_ptr(x86::esp, 0x28));
		a.push(x86::edx);						 // renderFxFlags
		a.push(x86::dword_ptr(x86::esp, 0x28)); // entnum
		a.push(x86::eax);						 // pose
		a.push(x86::ecx);						 // obj
		a.call(GRenderer::SceneModel);
		a.add(x86::esp, 0x10);
		a.test(x86::al, x86::al);
		a.popad();
		a.jz(skip);
		a.jmp(ASM_TRAMPOLINE(R_AddDObjToScene_h));

		a.bind(skip);
		a.ret();
	}

	// Reached once CG_Player knows it is drawing the player the view belongs to, which it goes on to only
	// in third person.
	ASM_FUNCTION(CG_Player_h)
	{
		Label skip = a.newLabel();

		a.pushad();
		a.call(GVRBody::PlayerVisible);
		a.test(x86::al, x86::al);
		a.popad();
		a.jz(skip);
		a.jmp(0x4453BD);

		a.bind(skip);
		a.jmp(0x4454FD);
	}
}
