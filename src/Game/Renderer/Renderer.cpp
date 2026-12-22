#include "Renderer.hpp"

#include "Game/Player/PMove.hpp"
#include "Game/Renderer/Drawing/Draw2D.hpp"
#include "Game/Renderer/Drawing/Draw3D.hpp"
#include "Game/Renderer/Ghost.hpp"
#include "Game/Renderer/Materials.hpp"
#include "Game/Renderer/Modules/Modules.hpp"
#include "Game/Renderer/Portal/Portal.hpp"
#include "Game/Renderer/SSAO/SSAO.hpp"
#include "Game/Renderer/Shadows.hpp"
#include "Game/Renderer/UI/About.hpp"
#include "Game/Renderer/UI/UI.hpp"
#include "Game/Renderer/VR/Body.hpp"
#include "Game/Renderer/VR/VR.hpp"
#include "Game/Renderer/Water/Water.hpp"
#include "Game/System/AssetDump.hpp"
#include "Game/System/Assets.hpp"
#include "Game/System/CdKey.hpp"
#include "Game/System/Channel.hpp"
#include "Game/System/Demo.hpp"
#include "Game/System/Discord.hpp"
#include "Game/System/Download.hpp"
#include "Game/System/Master.hpp"
#include "Game/System/Mouse.hpp"
#include "Game/System/NetSim.hpp"
#include "Game/System/Patch.hpp"
#include "Game/System/Protocol.hpp"
#include "Game/System/QoS.hpp"
#include "Game/System/Rank.hpp"
#include "Game/System/Rcon.hpp"
#include "Game/System/ServerFilter.hpp"
#include "Game/System/ServerGhost.hpp"
#include "Game/System/Shell.hpp"
#include "Game/System/System.hpp"
#include "Game/System/Timestep.hpp"

namespace IW3SR
{
	void GRenderer::Initialize()
	{
		R_Init_h();

		IDirect3DDevice9_Reset_h.Update(VTABLE(dx->device, 16));
		IDirect3DDevice9_EndScene_h.Update(VTABLE(dx->device, 42));

		GSystem::Initialize();

		Dvar::InitializeRenderer();
		GPortal::Initialize();
		GWater::Initialize();
		GSSAO::Initialize();
		Modules::Deserialize();

		DX9GraphicsContext::Swap(dx->d3d9, dx->device);
		Renderer::Initialize(RendererBackend::DX9);
		GUI::Initialize();
		GVR::Initialize();
	}

	void GRenderer::Shutdown(int window)
	{
		Swaps.Clear();
		GPortal::Shutdown();
		GWater::Shutdown();
		GSSAO::Shutdown();
		if (window)
			GVR::Shutdown();

		Browser::Lock();
		Renderer::Shutdown();
		Modules::Serialize();
		Browser::Unlock();

		R_Shutdown_h(window);
	}

	void GRenderer::DrawViewpos()
	{
		if (Patch::UseCoD4X)
			return;

		static const auto enabled = Dvar::Find("debug_show_viewpos");
		if (!enabled || !enabled->current.enabled || !cgs || !clients)
			return;

		static GText text{ "", FONT_NORMAL, -10, 60, 1.2, vec4(1) };

		const vec3& origin = cgs->refdef.vieworg;
		const vec3& angles = clients->viewangles;

		text.Value = std::format("{:.1f} {:.1f} {:.1f}\n{:.1f} {:.1f} {:.1f}", origin.x, origin.y, origin.z, angles.x,
			angles.y, angles.z);

		text.SetRectAlignment(Horizontal::Right, Vertical::Fullscreen);
		text.SetAlignment(Alignment::Right, Alignment::Top);
		text.Render();
	}

	// The headset's frame has to be waited for before the portal views are drawn into it.
	void GRenderer::BeginFrame()
	{
		GShadows::BeginFrame();
		if (!GPortal::Rendering)
			GVR::BeginFrame();
		GWater::BeginFrame();
		GPortal::BeginFrame();
	}

	void GRenderer::CalculateFPS()
	{
		if (!GPortal::Rendering)
			CG_CalculateFPS_h();
	}

	void GRenderer::Draw2D(int localClientNum)
	{
		CG_DrawCrosshair_h(localClientNum);
		GPortal::DrawDebug();
		GWater::DrawDebug();
		GSSAO::DrawDebug();
		DrawViewpos();

		EventRenderer2D event;
		Application::Dispatch(event);
	}

	void GRenderer::Draw3D(GfxCmdBufInput* cmd, GfxViewInfo* viewInfo, GfxCmdBufSourceState* src, GfxCmdBufState* buf)
	{
		RB_EndSceneRendering_h(cmd, viewInfo, src, buf);
		if (GPortal::Rendering)
			return;

		GDraw3D::Render();

		EventRenderer3D event;
		Application::Dispatch(event);
	}

	// Lights, the sun and emissive surfaces (glows, effects) are drawn after this, so the occlusion leaves them alone.
	void GRenderer::DrawLit(const GfxViewInfo* viewInfo)
	{
		if (!GPortal::Rendering)
			GSSAO::Render(viewInfo);
	}

	void GRenderer::DrawVersion()
	{
		constexpr size_t COD4X_VERSION_OFFSET = 8;
		constexpr size_t COD4X_VERSION_LENGTH = 4;
		constexpr float VERSION_MARGIN = 10.0f;

		static GText text{ "", FONT_NORMAL, -VERSION_MARGIN, 450, 1.4, vec4(1) };

		if (text.Value.empty())
		{
			static const auto shortversion = Dvar::Find("shortversion");
			const std::string_view shortversionString = shortversion->current.string;

			text.Value = std::format("CoD4 {}\nIW3SR {}", shortversionString, APPLICATION_VERSION);
			if (COD4X_BASE)
			{
				static const auto version = Dvar::Find("version");
				const std::string_view versionString = version->current.string;

				const auto cod4xversion = versionString.size() >= COD4X_VERSION_OFFSET + COD4X_VERSION_LENGTH
					? versionString.substr(COD4X_VERSION_OFFSET, COD4X_VERSION_LENGTH)
					: versionString;

				text.Value =
					std::format("CoD4 {}\nCoD4x {}\nIW3SR {}", shortversionString, cod4xversion, APPLICATION_VERSION);
			}
			text.SetRectAlignment(Horizontal::Right, Vertical::Fullscreen);
			text.SetAlignment(Alignment::Right, Alignment::Top);
		}
		text.Render();
	}

	void GRenderer::EndFrame()
	{
		GSSAO::RequestDepth();
		GWater::RequestDepth();
		R_EndFrame_h();
	}

	// The engine draws float-Z only for depth of field or for an emissive material that reads it. Here this frame's
	// views are final and not yet with the backend, so the rest of the readers can ask for it too.
	bool GRenderer::RequestFloatZ()
	{
		// GfxViewInfo's real stride, the one GPortal::BeginCommandList inlines.
		constexpr size_t VIEW_INFO_STRIDE = 0x67B0;

		const GfxRenderTarget& target = gfx_renderTargets[R_RENDERTARGET_FLOAT_Z];
		const GfxBackEndData* data = gfx_frontEndDataOut ? *gfx_frontEndDataOut : nullptr;
		if (!target.surface.color || !target.image || !data || !data->viewInfo || data->viewInfoCount <= 0)
			return false;

		for (int i = 0; i < data->viewInfoCount; i++)
			reinterpret_cast<GfxViewInfo*>(reinterpret_cast<uint8_t*>(data->viewInfo) + i * VIEW_INFO_STRIDE)->needsFloatZ =
				true;
		return true;
	}

	// Every model with a pose passes here on its way into the scene, with the render flags it goes in with,
	// and false keeps it out.
	bool GRenderer::SceneModel(DObj_s* obj, const cpose_t* pose, int entnum, uint32_t* renderFx)
	{
		if (!ServerGhost::SceneModel(pose, entnum))
			return false;

		PMove::SceneModel(obj, const_cast<cpose_t*>(pose), entnum);
		*renderFx |= GGhost::SceneFlags(entnum);
		return GVRBody::SceneModel(obj, pose, entnum);
	}

	void GRenderer::ExecuteRenderCommandsLoop(void* cmds)
	{
		GVR::SharedCommands(cmds);

		// HLSL offline gameTime constants
		if (client_ui->connectionState != CA_ACTIVE)
			R_SetGameTime(gfx_cmdBufSourceState, UI::Time());
	}

	void GRenderer::Frame(IDirect3DDevice9* device)
	{
		// An offscreen portal pass ends its own scene; the overlay belongs to the visible frame only.
		if (GPortal::Rendering)
		{
			IDirect3DDevice9_EndScene_h(device);
			return;
		}
		GPortal::EndFrame(); // the world has been drawn, so the borrowed colour maps go back here
		GWater::EndFrame();

		if (PendingMaterialUpdate.exchange(false))
			ApplyMaterials();
		Tasks.Submit();
		GVR::BeforeOverlay();
		Renderer::Frame();
		SaveSettings();
		Input::Reset();
		Console::Frame();
		GVR::AfterOverlay();

		IDirect3DDevice9_EndScene_h(device);
		GVR::Submit();
	}

	// Once the menu closes, rather than only with the renderer, so a crash loses nothing the player set.
	void GRenderer::SaveSettings()
	{
		static bool wasOpen = false;
		const bool closed = wasOpen && !UI::Open;
		wasOpen = UI::Open;

		if (closed && UI::Active)
		{
			Modules::Save();
			UI::Save();
		}
	}

	HRESULT GRenderer::Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* pPresentationParameters)
	{
		GVR::PresentSize(pPresentationParameters);
		DX9GraphicsContext::PresentParameters = *pPresentationParameters;

		HRESULT hr = device->TestCooperativeLevel();
		if (hr != D3D_OK && hr != D3DERR_DEVICENOTRESET)
			return IDirect3DDevice9_Reset_h(device, pPresentationParameters);

		Browser::Lock();
		Swaps.Clear();
		GPortal::Shutdown(); // hand the colour maps back before the render targets are released
		GWater::Shutdown();
		GSSAO::Shutdown();

		GPUResource::NotifyBeforeReset();
		ImGui_ImplAPI_InvalidateDeviceObjects();
		hr = IDirect3DDevice9_Reset_h(device, pPresentationParameters);

		if (SUCCEEDED(hr))
		{
			GPUResource::NotifyAfterReset();
			ImGui_ImplAPI_CreateDeviceObjects();
			PendingMaterialUpdate = true;
		}
		Browser::Unlock();
		return hr;
	}

	// R_RenderScene updates the sound for client 0, so the water and portal passes did as well, before
	// cgame renewed the frame's loops: every looping sound stopped and started over from its first samples.
	void GRenderer::UpdateLoopingSounds()
	{
		if (!GPortal::Rendering)
			SND_UpdateLoopingSounds_h();
	}

	// Deferred to the next visible frame so the swaps are only ever touched from the render thread.
	void GRenderer::UpdateMaterials()
	{
		PendingMaterialUpdate = true;
	}

	// A zone unload releases whatever texture its images hold at that moment, so a swap still in place
	// would release ours and leak the map's own.
	void GRenderer::ReleaseMaterials()
	{
		Swaps.Clear();
	}

	void GRenderer::ApplyMaterials()
	{
		// Put back first: adding over a live swap would record the swapped texture as the original.
		Swaps.Clear();
		GMaterials::WarnOnOverflow();

		if (!rgp->world)
			return;

		Material** const sorted = GMaterials::Sorted();

		const int count = std::min(rgp->materialCount, GMaterials::PoolSize());

		for (int i = 0; i < count; i++)
		{
			const auto material = sorted[i];
			if (!material || !material->info.name)
				continue;

			const std::string_view name = material->info.name;

			if (name == "mc/sr_screen")
			{
				if (!material->textureCount || !material->textureTable || !material->textureTable[0].u.image)
					continue;

				auto instance = Browser::Get("browser");
				if (instance && instance->Open && instance->Texture)
				{
					auto dxTexture = std::static_pointer_cast<DX9Texture>(instance->Texture);
					Swaps.Add("sr_screen", reinterpret_cast<void**>(&material->textureTable[0].u.image->texture.map),
						dxTexture->Data);
				}
			}
		}
		for (int i = 0; i < rgp->world->reflectionProbeCount; i++)
		{
			const auto probe = &rgp->world->reflectionProbes[i];
			if (!probe->reflectionImage || !probe->reflectionImage->texture.cubemap)
				continue;

			if (IsRedCubemap(probe->reflectionImage->texture.cubemap))
			{
				Swaps.Add(std::format("probe_{}", i),
					reinterpret_cast<void**>(&probe->reflectionImage->texture.cubemap),
					rgp->blackImageCube->texture.cubemap);
			}
		}
	}

	bool GRenderer::IsRedCubemap(IDirect3DCubeTexture9* cubemap)
	{
		// Anything else would be read as ARGB and misjudged.
		D3DSURFACE_DESC desc;
		if (FAILED(cubemap->GetLevelDesc(0, &desc)))
			return false;
		if (desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_X8R8G8B8)
			return false;

		IDirect3DSurface9* surface = nullptr;
		if (FAILED(cubemap->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_X, 0, &surface)))
			return false;

		D3DLOCKED_RECT lockedRect;
		if (FAILED(surface->LockRect(&lockedRect, nullptr, D3DLOCK_READONLY)))
		{
			surface->Release();
			return false;
		}
		const unsigned int pixel = *static_cast<const unsigned int*>(lockedRect.pBits);

		surface->UnlockRect();
		surface->Release();

		// The red channel at full alone would also match white or yellow sky, so the others must be low.
		const unsigned int r = (pixel >> 16) & 0xFF, g = (pixel >> 8) & 0xFF, b = pixel & 0xFF;
		return r == 0xFF && g < 0x40 && b < 0x40;
	}

	void GRenderer::AddCmdDrawText(const char** text, int maxChars, Font_s* font, float x, float y, float xScale,
		float yScale, float rotation, int style, const vec4& color)
	{
		static std::string buffer;
		buffer = *text;

		EventRendererText event(buffer, font, { x, y }, { xScale, yScale }, color);
		Application::Dispatch(event);

		*text = buffer.data();
	}

	void GRenderer::AddCmdDrawTextWithEffects(const char* text, int maxChars, Font_s* font, float x, float y,
		float xScale, float yScale, float rotation, const vec4& color, int style, const vec4& glowColor,
		Material* fxMaterial, Material* fxMaterialGlow, int fxBirthTime, int fxLetterTime, int fxDecayStartTime,
		int fxDecayDuration)
	{
		static std::string buffer;
		buffer = text;

		EventRendererText event(buffer, font, { x, y }, { xScale, yScale }, color);
		Application::Dispatch(event);

		R_AddCmdDrawTextWithEffects_h(buffer.data(), maxChars, font, x, y, xScale, yScale, rotation, color, style,
			glowColor, fxMaterial, fxMaterialGlow, fxBirthTime, fxLetterTime, fxDecayStartTime, fxDecayDuration);
	}
}
