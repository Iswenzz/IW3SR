#pragma once
#include "Game/Base.hpp"

namespace IW3SR
{
	class API GRenderer
	{
	public:
		static inline Dispatcher Tasks;

		static void Initialize();
		static void Shutdown(int window);

		static void BeginFrame();
		static void CalculateFPS();
		static void Draw2D(int localClientNum);
		static void Draw3D(GfxCmdBufInput* cmd, GfxViewInfo* viewInfo, GfxCmdBufSourceState* src, GfxCmdBufState* buf);
		static void DrawLit(const GfxViewInfo* viewInfo);
		static void DrawVersion();
		static void DrawViewpos();
		static void EndFrame();
		static void ExecuteRenderCommandsLoop(void* cmds);
		static bool RequestFloatZ();
		static bool SceneModel(DObj_s* obj, const cpose_t* pose, int entnum, uint32_t* renderFx);
		static void STDCALL Frame(IDirect3DDevice9* device);
		static void SaveSettings();
		static HRESULT STDCALL Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* pPresentationParameters);
		static void UpdateLoopingSounds();
		static void UpdateMaterials();
		static void ReleaseMaterials();

		static void AddCmdDrawText(const char** text, int maxChars, Font_s* font, float x, float y, float xScale,
			float yScale, float rotation, int style, const vec4& color);
		static void AddCmdDrawTextWithEffects(const char* text, int maxChars, Font_s* font, float x, float y,
			float xScale, float yScale, float rotation, const vec4& color, int style, const vec4& glowColor,
			Material* fxMaterial, Material* fxMaterialGlow, int fxBirthTime, int fxLetterTime, int fxDecayStartTime,
			int fxDecayDuration);

	private:
		static inline PointerSwap Swaps;
		static inline Ref<RHI::Texture> ScreenTexture; // the engine takes no reference to a map it draws
		static inline std::atomic<bool> PendingMaterialUpdate = false;

		static void ApplyMaterials();
		static bool IsRedCubemap(IDirect3DCubeTexture9* cubemap);
	};
}
