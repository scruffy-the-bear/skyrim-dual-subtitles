#include "Pause.h"

#include "Settings.h"

namespace ds::pause
{
	namespace
	{
		bool g_frozen{ false };  // set by us, so we never undo someone else's freeze

		void Set(bool a_frozen)
		{
			auto main = RE::Main::GetSingleton();
			if (!main) {
				return;
			}
			main->GetRuntimeData().freezeTime = a_frozen;
			g_frozen = a_frozen;
			logger::info("Pause: {}", a_frozen ? "frozen" : "resumed");
		}

		class InputSink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				const int key = Settings::Get().pauseKey;
				if (!a_event || key <= 0) {
					return RE::BSEventNotifyControl::kContinue;
				}
				for (auto e = *a_event; e; e = e->next) {
					if (e->GetEventType() != RE::INPUT_EVENT_TYPE::kButton || e->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
						continue;
					}
					auto button = e->AsButtonEvent();
					if (!button || !button->IsDown() || static_cast<int>(button->GetIDCode()) != key) {
						continue;
					}
					auto ui = RE::UI::GetSingleton();
					// Menus that pause the game (console, journal, inventory, the MCM's key setting) keep the key.
					if (!ui || ui->GameIsPaused()) {
						continue;
					}
					SKSE::GetTaskInterface()->AddTask([]() {
						Set(!g_frozen);
						RE::SendHUDMessage::ShowHUDMessage(g_frozen ? "Paused - press the key again to continue" : "Resumed", nullptr, false);
					});
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		static InputSink sink;
		if (auto input = RE::BSInputDeviceManager::GetSingleton()) {
			input->AddEventSink<RE::InputEvent*>(&sink);
			logger::info("Pause key: scan code {}", Settings::Get().pauseKey);
		}
	}

	void Reset()
	{
		if (g_frozen) {
			Set(false);
		}
	}
}
