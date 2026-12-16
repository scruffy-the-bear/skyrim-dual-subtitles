#include "PCH.h"

#include "Gloss.h"
#include "Papyrus.h"
#include "Pause.h"
#include "Settings.h"
#include "Interface.h"
#include "Names.h"
#include "UI.h"

namespace
{
	void SetupLog()
	{
		auto dir = SKSE::log::log_directory();
		if (!dir) {
			return;
		}
		*dir /= "DualSubs.log";
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(dir->string(), true);
		auto log = std::make_shared<spdlog::logger>("global", std::move(sink));
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v");
	}

	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (a_msg->type == SKSE::MessagingInterface::kPreLoadGame || a_msg->type == SKSE::MessagingInterface::kNewGame) {
			ds::pause::Reset();
		}
		if (a_msg->type == SKSE::MessagingInterface::kPostLoadGame) {
			ds::pause::Reset();
			ds::names::RepairPlayerName();
			return;
		}
		if (a_msg->type != SKSE::MessagingInterface::kDataLoaded) {
			return;
		}
		ds::Settings::Get().Load();
		ds::Gloss::Get().Load();
		ds::Refresh(true);
		ds::ui::Install();
		ds::pause::Install();
		logger::info("Ready: game language {}, second language {}",
			ds::kLangFiles[ds::GameLanguage()], ds::kLangFiles[ds::EffectiveSecondLanguage()]);
		if (const auto advice = ds::iface::FontAdvice(ds::GameLanguage(), ds::EffectiveSecondLanguage()); !advice.empty()) {
			logger::warn("Font: {}", advice);
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SetupLog();
	logger::info("DualSubs {} loaded, game {}", "2.2.1", a_skse->RuntimeVersion().string());
	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	SKSE::GetPapyrusInterface()->Register(ds::papyrus::Register);
	return true;
}
