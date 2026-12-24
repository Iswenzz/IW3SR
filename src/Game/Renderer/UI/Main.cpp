#include "Main.hpp"

#include "About.hpp"

#include "Engine/Backend/ImGUI/UI/Themes.hpp"

#include "Game/System/Dvar.hpp"
#include "Game/System/Patch.hpp"

namespace IW3SR::UC
{
	namespace
	{
		constexpr float SidebarRatio = 0.3f;
		constexpr float DefaultWidth = 416;
		constexpr float DefaultHeight = 300;
		constexpr float MinWidth = 416;
		constexpr float MinHeight = 300;

		constexpr auto Dot = " \xC2\xB7 ";

		// Panels that lay out to fit exactly; only the lists inside them scroll.
		constexpr ImGuiWindowFlags Fixed = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

		constexpr auto SidebarColor = ImVec4(0.00f, 0.00f, 0.00f, 0.25f);
		constexpr auto PanelColor = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
		constexpr auto RowColor = ImVec4(1.00f, 1.00f, 1.00f, 0.10f);
		constexpr auto RowHoveredColor = ImVec4(1.00f, 1.00f, 1.00f, 0.06f);
		constexpr auto RowActiveColor = ImVec4(1.00f, 1.00f, 1.00f, 0.14f);
		constexpr auto HighlightColor = ImVec4(0.00f, 1.00f, 1.00f, 1.00f);

		char Lower(char c)
		{
			return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
		}

		std::string Upper(std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(),
				[](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
			return text;
		}

		bool Contains(const std::string& text, const std::string& needle)
		{
			const auto it = std::search(text.begin(), text.end(), needle.begin(), needle.end(),
				[](char a, char b) { return Lower(a) == Lower(b); });
			return it != text.end();
		}

		Ref<Module> Find(const std::string& id)
		{
			const auto it = IW3SR::Modules::Entries.find(id);
			return it != IW3SR::Modules::Entries.end() ? it->second : nullptr;
		}

		float RowHeight()
		{
			return ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 1.5f;
		}

		vec2 ToggleSize()
		{
			const float height = ImGui::GetFontSize() + ImGui::GetStyle().FramePadding.y * 0.5f;
			return { height * 1.9f, height };
		}

		void BeginPanel(const std::string& id, const vec2& size, const ImVec4& background, ImGuiChildFlags flags = 0,
			ImGuiWindowFlags window = 0)
		{
			ImGui::PushStyleColor(ImGuiCol_ChildBg, background);
			ImGui::BeginChild(id.c_str(), size, flags, window);
			ImGui::PopStyleColor();
		}

		// A switch bound straight to a boolean dvar, so the console and the panel stay in step.
		void Setting(const char* label, const char* name, const char* tooltip)
		{
			const auto dvar = Dvar::Find(name);
			if (!dvar)
				return;

			ImGui::Property(label);
			if (ImGui::Switch(std::string("##") + name, &dvar->current.enabled))
				Dvar::SetBool(dvar, dvar->current.enabled);
			ImGui::Tooltip(std::string(tooltip) + "\n\n" + name);
		}

		// Set the way the console sets it (the external source; the internal one skips the latch), so a
		// latched dvar keeps its value for the next restart. Latching alone does not flag the config.
		void SetDvar(const dvar_s* dvar, const std::string& value)
		{
			Dvar_SetFromStringByNameFromSource(dvar->name, value.c_str(), 1);
			dvar_modifiedFlags |= dvar->flags;
		}

		bool Latched(const dvar_s* dvar)
		{
			return dvar->flags & DVAR_LATCHED;
		}

		// Flags a latched dvar whose new value still waits for vid_restart.
		bool Pending(const dvar_s* dvar)
		{
			if (!Latched(dvar))
				return false;
			return dvar->type == DvarType::BOOLEAN ? dvar->latched.enabled != dvar->current.enabled
				: dvar->latched.value != dvar->current.value;
		}

		void PendingIcon(const dvar_s* dvar)
		{
			if (!Pending(dvar))
				return;
			ImGui::SameLine();
			ImGui::TextDisabled(ICON_FA_ROTATE_RIGHT);
			ImGui::Tooltip("Applies on vid_restart.");
		}

		// A switch that shows a latched dvar's next value rather than the one in use.
		void LatchedSetting(const char* label, const char* name, const char* tooltip)
		{
			const auto dvar = Dvar::Find(name);
			if (!dvar)
				return;

			bool value = dvar->latched.enabled;
			ImGui::Property(label);
			if (ImGui::Switch(std::string("##") + name, &value))
				SetDvar(dvar, value ? "1" : "0");
			ImGui::Tooltip(std::string(tooltip) + "\n\n" + name);
			PendingIcon(dvar);
		}

		void Slider(const char* label, const char* name, const char* format, const char* tooltip)
		{
			const auto dvar = Dvar::Find(name);
			if (!dvar)
				return;

			float value = Latched(dvar) ? dvar->latched.value : dvar->current.value;
			ImGui::Property(label, Pending(dvar) ? ImGui::GetFontSize() : 0.0f);
			if (ImGui::SliderFloat((std::string("##") + name).c_str(), &value, dvar->domain.value.min,
					dvar->domain.value.max, format, ImGuiSliderFlags_AlwaysClamp))
				SetDvar(dvar, std::to_string(value));
			ImGui::Tooltip(std::string(tooltip) + "\n\n" + name);
			PendingIcon(dvar);
		}

		// Marks the selected row with an accent bar over its left edge.
		void Accent()
		{
			const vec2 min = ImGui::GetItemRectMin();
			const vec2 max = ImGui::GetItemRectMax();
			const float width = ImGui::GetFontSize() * 0.15f;

			ImGui::GetWindowDrawList()->AddRectFilled(min, { min.x + width, max.y },
				ImGui::GetColorU32(ImGuiCol_ButtonActive));
		}
	}

	Main::Main() : Frame(APPLICATION_ID)
	{
		Reset();
		SetFlags(ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar);

		Open = true;
	}

	// Runs after the saved layout is restored: the panel needs room, so layouts left over from a
	// smaller window are dropped back to the default rect.
	void Main::Initialize()
	{
		Open = true;

		if (Size.x < MinWidth || Size.y < MinHeight)
			Reset();
	}

	void Main::Reset()
	{
		SetRect(DefaultWidth * -0.5f, DefaultHeight * -0.5f, DefaultWidth, DefaultHeight);
		SetRectAlignment(Horizontal::Center, Vertical::Center);
	}

	void Main::OnRender()
	{
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 0, 0 });
		Begin();
		ImGui::PopStyleVar();

		const float width = ImGui::GetContentRegionAvail().x;

		Sidebar(ImClamp(width * SidebarRatio, ImGui::GetFontSize() * 8.0f, width * 0.5f));
		ImGui::SameLine(0, 0);
		Details();

		End();

		// Closing the window closes the menu; the menu key is what brings both back.
		if (!Open)
		{
			Open = true;
			UI::Open = false;
		}
	}

	void Main::Sidebar(float width)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		// Spacing, separator, spacing and the three footer rows; a horizontal separator adds no
		// height of its own.
		const float footer = RowHeight() * 3.0f + style.ItemSpacing.y * 7.0f;

		BeginPanel("##sidebar", { width, 0 }, SidebarColor, ImGuiChildFlags_AlwaysUseWindowPadding, Fixed);

		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint("##filter", ICON_FA_MAGNIFYING_GLASS "  Search", &Filter);
		ImGui::Spacing();

		ImGui::PushStyleColor(ImGuiCol_Header, RowColor);
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, RowHoveredColor);
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, RowActiveColor);

		BeginPanel("##list", { 0, -footer }, PanelColor);

		std::map<std::string, std::vector<Ref<Module>>> groups;
		for (const auto& [_, entry] : IW3SR::Modules::Entries)
		{
			if (Matches(entry))
				groups[entry->Group].push_back(entry);
		}
		for (auto& [group, entries] : groups)
		{
			std::sort(entries.begin(), entries.end(),
				[](const Ref<Module>& a, const Ref<Module>& b) { return a->Name < b->Name; });

			Category(group);
			for (const auto& entry : entries)
				Entry(entry);

			ImGui::Spacing();
		}
		if (groups.empty())
			ImGui::TextDisabled("No modules found.");

		ImGui::EndChild();

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		Link(Page::Settings, ICON_FA_GEAR "  Settings");
		Link(Page::Theme, ICON_FA_PAINTBRUSH "  Theme");
		Link(Page::About, ICON_FA_CIRCLE_INFO "  About", About::UpdateAvailable);

		ImGui::PopStyleColor(3);
		ImGui::EndChild();
	}

	void Main::Category(const std::string& group)
	{
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetStyle().FramePadding.x);
		ImGui::TextDisabled("%s", Upper(group).c_str());
		ImGui::Spacing();
	}

	void Main::Entry(const Ref<Module>& entry)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const vec2 toggle = ToggleSize();
		const float height = RowHeight();
		const float width = ImGui::GetContentRegionAvail().x;
		const vec2 cursor = ImGui::GetCursorPos();
		const bool selected = Current == Page::Modules && Selected == entry->ID;

		ImGui::PushID(entry->ID.c_str());
		ImGui::SetNextItemAllowOverlap();

		if (ImGui::Selectable("##entry", selected, ImGuiSelectableFlags_AllowOverlap, { 0, height }))
		{
			Selected = entry->ID;
			Current = Page::Modules;
		}
		if (selected)
			Accent();

		ImGui::SetCursorPos(
			{ cursor.x + style.FramePadding.x * 3.0f, cursor.y + (height - ImGui::GetFontSize()) * 0.5f });
		ImGui::TextColored(ImGui::GetStyleColorVec4(entry->IsEnabled ? ImGuiCol_Text : ImGuiCol_TextDisabled), "%s",
			entry->Name.c_str());

		ImGui::SetCursorPos({ cursor.x + width - toggle.x, cursor.y + (height - toggle.y) * 0.5f });
		if (ImGui::Toggle("##toggle", &entry->IsEnabled, toggle))
			entry->IsEnabled ? entry->Initialize() : entry->Release();

		ImGui::SetCursorPos({ cursor.x, cursor.y + height + style.ItemSpacing.y * 0.5f });
		ImGui::PopID();
	}

	// A footer row: same shape as a module entry, but it switches the panel to a page of its own.
	void Main::Link(Page page, const std::string& label, bool highlight)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		const float height = RowHeight();
		const bool selected = Current == page;
		// Taken before the row: a selectable draws half an item spacing outside the size asked of
		// it, so its own rect is not what the label is centred against.
		const vec2 origin = ImGui::GetCursorScreenPos();

		ImGui::PushID(label.c_str());

		if (ImGui::Selectable("##link", selected, 0, { 0, height }))
			Current = page;
		if (selected)
			Accent();

		// Drawn over the row rather than placed with the cursor: leaving the cursor past the last
		// row is what grows the panel, and this is the last thing in it.
		const vec4 color = highlight ? HighlightColor : ImGui::GetStyleColorVec4(ImGuiCol_Text);

		ImGui::GetWindowDrawList()->AddText(
			{ origin.x + style.FramePadding.x, origin.y + (height - ImGui::GetFontSize()) * 0.5f },
			ImGui::GetColorU32(color), label.c_str());

		ImGui::PopID();
	}

	void Main::Details()
	{
		BeginPanel("##details", { 0, 0 }, PanelColor, ImGuiChildFlags_AlwaysUseWindowPadding, Fixed);

		switch (Current)
		{
		case Page::Settings:
			Settings();
			break;
		case Page::Theme:
			Theme();
			break;
		case Page::About:
			Header("About", std::string(APPLICATION_ID) + Dot + "Version " APPLICATION_VERSION);

			BeginPanel("##about", { 0, 0 }, PanelColor);
			About::Render();
			ImGui::EndChild();
			break;
		default:
			if (const auto entry = Find(Selected))
			{
				ImGui::PushID(entry->ID.c_str());
				Header(entry->Name, entry->Group + Dot + entry->ID);

				BeginPanel("##content", { 0, 0 }, PanelColor);
				const float cursor = ImGui::GetCursorPosY();
				entry->Menu();

				if (ImGui::GetCursorPosY() == cursor)
					ImGui::TextDisabled("This module has no options.");
				ImGui::EndChild();
				ImGui::PopID();
			}
			else
			{
				Placeholder();
			}
			break;
		}
		ImGui::EndChild();
	}

	void Main::Header(const std::string& title, const std::string& subtitle)
	{
		ImGui::PushFont(ImGui::H3);
		ImGui::TextUnformatted(title.c_str());
		ImGui::PopFont();
		ImGui::TextDisabled("%s", subtitle.c_str());

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();
	}

	void Main::Settings()
	{
		Header("Settings", std::string("Interface") + Dot + "Input" + Dot + "Client" + Dot + "VR");

		BeginPanel("##settings", { 0, 0 }, PanelColor);
		if (ImGui::BeginSection("Interface"))
		{
			ImGui::Property("Menu Key");
			ImGui::Keybind("##menu", &UI::KeyOpen.Input, false, vec2(-FLT_MIN, 0));
			ImGui::Property("Design Mode");
			ImGui::Switch("##design", &UI::DesignMode);
			ImGui::Tooltip(
				"While the menu is open, the mod's on-screen panels get a frame you can drag\n"
				"to move them and pull at the edges to resize them.");
			ImGui::EndSection();
		}
		if (ImGui::BeginSection("Input"))
		{
			Setting("Raw Input", "sr_rawinput",
				"Reads the mouse through raw input instead of the Windows pointer.\n"
				"Drops pointer acceleration and the movement the old path lost at the\n"
				"edges of the screen, and stays smooth and stable on the frame rate at\n"
				"high polling rates, where 1000 Hz and above used to stutter and flicker.");
			ImGui::EndSection();
		}
		if (ImGui::BeginSection("Client"))
		{
			const auto saved = UI::Serialized.find("CoD4X");
			bool allow = saved == UI::Serialized.end() || !saved->is_boolean() || saved->get<bool>();

			ImGui::Property("Use CoD4X");
			if (ImGui::Switch("##cod4x", &allow))
				UI::Serialized["CoD4X"] = allow;
			ImGui::Tooltip("Applies on the next launch.");
			if (allow != Patch::UseCoD4X)
			{
				ImGui::SameLine();
				ImGui::TextDisabled(ICON_FA_ROTATE_RIGHT);
				ImGui::Tooltip("Restart the game to apply.");
			}
			ImGui::EndSection();
		}
		if (ImGui::BeginSection("VR"))
		{
			LatchedSetting("Enabled", "sr_vr",
				"Plays in an OpenXR headset, through the runtime set as active (SteamVR, Meta).\n"
				"The window keeps a mirror of the view.");
			Slider("Resolution", "sr_vr_scale", "%.2fx",
				"Render size, relative to what the headset asks for. Above 1 is sharper and slower.");
			Slider("HUD Width", "sr_vr_hud_fov", "%.0f deg",
				"How wide the HUD, menus and console panel float in front of you.");
			Slider("Turn Speed", "sr_vr_turn_speed", "%.0f deg/s", "Turning speed on the right stick.");
			Setting("Body", "sr_vr_body",
				"Draws your own body and the weapon in your hand. Off, you see neither,\n"
				"while others still see your body move.");
			Setting("Weapon", "sr_vr_gun", "Draws the weapon in your hand.");

			const auto enabled = Dvar::Find("sr_vr");
			const auto scale = Dvar::Find("sr_vr_scale");
			const bool pending = (enabled && Pending(enabled)) || (scale && Pending(scale));

			ImGui::BeginDisabled(!pending);
			if (ImGui::Button("Apply (vid_restart)", ImVec2(-FLT_MIN, 0)))
				Cbuf_AddText(0, "vid_restart\n");
			ImGui::EndDisabled();

			ImGui::BeginDisabled(!enabled || !enabled->current.enabled);
			if (ImGui::Button("Recenter", ImVec2(-FLT_MIN, 0)))
				Cbuf_AddText(0, "sr_vr_recenter\n");
			ImGui::Tooltip("Faces the view forward from where you stand. Also on a right stick click.");
			ImGui::EndDisabled();
			ImGui::EndSection();
		}
		if (System::IsDebug() && ImGui::BeginSection("Debug", false))
		{
			if (ImGui::Button(IsReloading ? "Reloading..." : "Reload Plugins", ImVec2(-FLT_MIN, 0)))
				Reload();
			ImGui::Tooltip("Rebuilds the plugins and swaps them in without restarting the game.");

			if (ImGui::Button("Memory Editor", ImVec2(-FLT_MIN, 0)))
				UI::OpenWindow("Memory");

			if (ImGui::Button("Crash", ImVec2(-FLT_MIN, 0)))
				*reinterpret_cast<volatile int*>(0) = 0;
			ImGui::Tooltip(
				"Faults on purpose, to check the handler end to end: dump written, the\n"
				"reporter window opens, and the copy lands in Reports.");
			ImGui::EndSection();
		}
		ImGui::EndChild();
	}

	void Main::Theme()
	{
		Header("Theme", std::string("Colors") + Dot + "Style" + Dot + "Plots");

		BeginPanel("##theme", { 0, 0 }, PanelColor);
		if (const auto themes = std::dynamic_pointer_cast<IzEngine::UC::Themes>(UI::GetWindow("Themes")))
			themes->Content();
		ImGui::EndChild();
	}

	void Main::Placeholder()
	{
		constexpr auto text = "Select a module";

		const ImGuiStyle& style = ImGui::GetStyle();
		const vec2 cursor = ImGui::GetCursorPos();
		const vec2 avail = ImGui::GetContentRegionAvail();
		const vec2 icon = ImGui::CalcTextSize(ICON_FA_CUBES);
		const vec2 size = ImGui::CalcTextSize(text);
		const float height = icon.y + style.ItemSpacing.y + size.y;

		ImGui::SetCursorPos({ cursor.x + (avail.x - icon.x) * 0.5f, cursor.y + (avail.y - height) * 0.5f });
		ImGui::TextDisabled("%s", ICON_FA_CUBES);

		ImGui::SetCursorPosX(cursor.x + (avail.x - size.x) * 0.5f);
		ImGui::TextDisabled("%s", text);
	}

	void Main::Reload()
	{
		if (IsReloading)
			return;

		IsReloading = true;

		Plugins::Shutdown();
		Plugins::Free();
		IW3SR::Modules::Serialize();

		std::thread([this] { Compile(); }).detach();
	}

	void Main::Compile()
	{
		if (!std::filesystem::exists(CMAKE_BINARY_DIR))
		{
			IsReloading = false;
			return;
		}
		system("cd /d \"" CMAKE_BINARY_DIR "\" && cmake --build . --config Debug --target Install");

		GRenderer::Tasks.Add(
			[this]()
			{
				IW3SR::Modules::Deserialize();
				Plugins::Load();
				Plugins::Initialize();
				IsReloading = false;
			});
	}

	bool Main::Matches(const Ref<Module>& entry) const
	{
		if (Filter.empty())
			return true;
		return Contains(entry->Name, Filter) || Contains(entry->Group, Filter);
	}
}
