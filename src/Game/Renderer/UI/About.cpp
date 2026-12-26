#include "About.hpp"

#include "Engine/Core/IO/Zip.hpp"
#include "Engine/Core/Network/HTTP.hpp"
#include "Engine/Core/System/Environment.hpp"
#include "Engine/Core/System/ThreadPool.hpp"

#include "Game/System/System.hpp"

#include <shellapi.h>

namespace IW3SR::UC
{
	static std::optional<std::array<int, 3>> ParseVersion(std::string_view text)
	{
		std::array<int, 3> version = {};
		const char* cursor = text.data();
		const char* const end = text.data() + text.size();

		for (size_t i = 0; i < version.size(); i++)
		{
			if (i && (cursor == end || *cursor++ != '.'))
				return std::nullopt;

			const auto [next, error] = std::from_chars(cursor, end, version[i]);
			if (error != std::errc{})
				return std::nullopt;
			cursor = next;
		}
		if (cursor != end)
			return std::nullopt;
		return version;
	}

	// The renderer starts again with every map; once a run is enough to ask.
	void About::Initialize()
	{
		static bool checked = false;
		if (!checked)
			CheckUpdate();
		checked = true;
	}

	// A path as the updater script takes it: the script is read as UTF-8, with '%' its escape.
	static std::string ScriptPath(const std::filesystem::path& path)
	{
		std::string text;
		for (const char8_t c : path.u8string())
			text.append(c == u8'%' ? 2 : 1, static_cast<char>(c));
		return text;
	}

	void About::CheckUpdate()
	{
		static bool notified = false;
		Checking = true;
		StatusMessage = "Checking for updates...";

		auto req = HTTP::Get("https://iswenzz.com/static/updates/iw3sr/version.txt",
			[](const HTTPResponse& response)
			{
				std::string latest = response.Body;
				const auto space = [](unsigned char c) { return std::isspace(c); };
				latest.erase(latest.begin(), std::ranges::find_if_not(latest, space));
				latest.erase(std::find_if_not(latest.rbegin(), latest.rend(), space).base(), latest.end());

				const auto remote = ParseVersion(latest);
				const bool ok = response.Code == 200 && remote;
				const bool newer = ok && *remote > *ParseVersion(APPLICATION_VERSION);

				GRenderer::Tasks.Add(
					[ok, newer, latest]()
					{
						Checking = false;
						if (!ok)
						{
							StatusMessage = "Failed to check for updates.";
							return;
						}
						if (!newer)
						{
							StatusMessage = "You are up to date.";
							return;
						}
						UpdateAvailable = true;
						LatestVersion = latest;
						StatusMessage = "Update available: " + LatestVersion;

						if (!notified)
						{
							notified = true;
							Notifications::Push(StatusMessage, NotificationLevel::Info, 6.0f, 2.0f);
						}
					});
			});

		req.Send();
	}

	void About::StartUpdate()
	{
		if (!UpdateAvailable || Downloading || Extracting)
			return;

		std::error_code ec;
		const std::filesystem::path tempDir = std::filesystem::temp_directory_path(ec) / "IW3SR";
		const std::filesystem::path zipPath = tempDir / "IW3SR.zip";
		const std::filesystem::path filesDir = tempDir / "files";
		const std::filesystem::path scriptPath = tempDir / "updater.bat";
		const std::filesystem::path gameDir = Environment::Path(Directory::Base);

		std::filesystem::remove_all(filesDir, ec);
		std::filesystem::create_directories(tempDir, ec);
		std::filesystem::create_directories(filesDir, ec);

		Downloading = true;
		Progress = 0.0f;
		StatusMessage = "Downloading...";

		auto req = HTTP::Get("https://iswenzz.com/static/updates/iw3sr/IW3SR.zip",
			[zipPath, filesDir, scriptPath, gameDir](const HTTPResponse& response)
			{
				const auto fail = [](std::string message)
				{
					GRenderer::Tasks.Add(
						[message = std::move(message)]()
						{
							Downloading = false;
							Extracting = false;
							StatusMessage = message;
						});
				};

				// The code is the one in the headers, which a transfer cut off halfway still carries.
				if (!response.Success || response.Code != 200)
					return fail("Download failed.");

				{
					std::ofstream file(zipPath, std::ios::binary);
					if (!file)
						return fail("Could not write the downloaded archive.");

					file.write(response.Body.data(), response.Body.size());
					if (!file)
						return fail("Could not write the downloaded archive.");
				}

				GRenderer::Tasks.Add(
					[]()
					{
						Downloading = false;
						Extracting = true;
						StatusMessage = "Extracting...";
					});

				if (!Zip::Extract(zipPath, filesDir))
					return fail("Extraction failed.");

				std::error_code ec;
				std::filesystem::remove(zipPath, ec);

				const std::string files = ScriptPath(filesDir);
				const std::string game = ScriptPath(gameDir);

				const std::string script =
					"@echo off\n"
					"chcp 65001 > nul\n"
					"title IW3SR\n"
					"echo Waiting for game to close...\n"
					"timeout /t 2 /nobreak > nul\n"
					":waitloop\n"
					"tasklist | find /i \"iw3mp.exe\" > nul\n"
					"if not errorlevel 1 (\n"
					"    timeout /t 1 /nobreak > nul\n"
					"    goto waitloop\n"
					")\n"
					"echo Copying files...\n"
					"xcopy /E /Y /I \"" + files + "\" \"" + game + "\"\n"
					"if errorlevel 1 (\n"
					"    echo.\n"
					"    echo The update could not be copied into the game folder. The new files are in:\n"
					"    echo \"" + files + "\"\n"
					"    pause\n"
					"    goto launch\n"
					")\n"
					"echo Cleaning up...\n"
					"rmdir /S /Q \"" + files + "\"\n"
					":launch\n"
					"echo Launching game...\n"
					"timeout /t 2 /nobreak > nul\n"
					"start \"\" /D \"" + game + "\" \"" + game + "\\iw3mp.exe\"\n"
					"exit\n";

				{
					std::ofstream file(scriptPath);
					if (!file)
						return fail("Could not write the updater script.");

					file << script;
					if (!file.flush())
						return fail("Could not write the updater script.");
				}

				GRenderer::Tasks.Add(
					[scriptPath]()
					{
						Extracting = false;
						const auto result = reinterpret_cast<INT_PTR>(
							ShellExecuteW(nullptr, L"open", scriptPath.c_str(), nullptr, nullptr, SW_SHOW));

						// Anything up to 32 is an error, and the game has no reason to close for one.
						if (result <= 32)
						{
							StatusMessage = "Could not start the updater.";
							return;
						}
						StatusMessage = "Launching updater...";
						GSystem::ExitRequested = true;
					});
			});

		req.TimeoutSeconds = 0;
		req.LowSpeedLimitBytes = 512;
		req.LowSpeedTimeSeconds = 30;
		req.OnProgress = [](float progress) { Progress = progress; };
		req.Send();
	}

	void About::Render()
	{
		constexpr auto description =
			"A client modification for Call of Duty 4, powered by IzEngine. "
			"It improves performance and gameplay with an in-game GUI, a runtime plugin system, new movement physics, "
			"and more.";

		constexpr float padding = 16;

		const bool showButton = (!Downloading && !Extracting) && (UpdateAvailable || !Checking);
		const bool showProgress = Downloading || Extracting;
		const bool showStatus = !StatusMessage.empty();

		const float width = ImGui::GetContentRegionAvail().x;
		const float logoSize = ImClamp(width * 0.35f, 72.0f, 160.0f);

		const Ref<RHI::Texture> logo = Textures::Load("Textures/Logo/sr.jpg");

		if (logo)
		{
			ImGui::Image(reinterpret_cast<ImTextureID>(logo->Native()), ImVec2(logoSize, logoSize));
			ImGui::SameLine(0.0f, padding);
		}
		ImGui::BeginGroup();
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
		ImGui::TextWrapped("%s", description);
		ImGui::PopTextWrapPos();

		ImGui::Spacing();
		ImGui::TextDisabled("Version " APPLICATION_VERSION);
		ImGui::EndGroup();

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		if (showStatus)
			ImGui::TextDisabled("%s", StatusMessage.c_str());

		if (showProgress)
		{
			ImGui::Spacing();
			ImGui::ProgressBar(Progress.load(), ImVec2(-1, 0));
		}
		if (showButton)
		{
			ImGui::Spacing();
			if (UpdateAvailable)
			{
				ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0.4, 1, 1));
				ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0.4, 1, 0.7));
				if (ImGui::Button("Update Now", ImVec2(-1, 0)))
					StartUpdate();
				ImGui::PopStyleColor(2);
			}
			else if (ImGui::Button("Check for Updates", ImVec2(-1, 0)))
			{
				CheckUpdate();
			}
		}
	}
}
