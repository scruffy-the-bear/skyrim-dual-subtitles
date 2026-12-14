#pragma once

namespace ds
{
	// Reloads tables for the current settings and refreshes names. Main thread.
	void Refresh(bool a_reloadTables);

	[[nodiscard]] int GameLanguage();
	[[nodiscard]] int EffectiveSecondLanguage();
}

namespace ds::papyrus
{
	// Native functions of script "DualSubs", used by the MCM.
	bool Register(RE::BSScript::IVirtualMachine* a_vm);
}
