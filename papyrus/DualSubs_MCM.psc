Scriptname DualSubs_MCM extends SKI_ConfigBase
{Mod Configuration Menu for Dual Language Subtitles. All state lives in DualSubs.dll.}

int _langOpt
int _modeOpt
int _aboveOpt
int[] _catOpts
string[] _langNames
string[] _modeNames

int Function GetVersion()
	return 1
EndFunction

Event OnConfigInit()
	ModName = "Dual Subtitles"
	Pages = new string[1]
	Pages[0] = "Settings"
EndEvent

Function BuildLists()
	_langNames = new string[9]
	int i = 0
	while i < 9
		_langNames[i] = DualSubs.GetLanguageName(i)
		i += 1
	endWhile
	_modeNames = new string[3]
	_modeNames[0] = "Grammatically correct"
	_modeNames[1] = "Gloss foreign line"
	_modeNames[2] = "Word for word"
EndFunction

Event OnPageReset(string a_page)
	BuildLists()
	SetCursorFillMode(TOP_TO_BOTTOM)

	AddHeaderOption("Languages")
	AddTextOption("Game language (Steam)", _langNames[DualSubs.GetGameLanguage()], OPTION_FLAG_DISABLED)
	_langOpt = AddMenuOption("Second language", _langNames[DualSubs.GetSecondLanguage()])
	_modeOpt = AddMenuOption("Translation style", _modeNames[DualSubs.GetMode()])
	_aboveOpt = AddToggleOption("Show translation first", DualSubs.GetTranslationAbove())
	AddEmptyOption()
	AddTextOption("Status", DualSubs.GetStatus(), OPTION_FLAG_DISABLED)

	SetCursorPosition(1)
	AddHeaderOption("Show both languages for")
	int count = DualSubs.GetCategoryCount()
	_catOpts = new int[16]
	int i = 0
	while i < count && i < 16
		_catOpts[i] = AddToggleOption(DualSubs.GetCategoryName(i), DualSubs.GetCategory(i))
		i += 1
	endWhile
EndEvent

Event OnOptionMenuOpen(int a_option)
	if a_option == _langOpt
		SetMenuDialogOptions(_langNames)
		SetMenuDialogStartIndex(DualSubs.GetSecondLanguage())
		SetMenuDialogDefaultIndex(6)
	elseif a_option == _modeOpt
		SetMenuDialogOptions(_modeNames)
		SetMenuDialogStartIndex(DualSubs.GetMode())
		SetMenuDialogDefaultIndex(0)
	endif
EndEvent

Event OnOptionMenuAccept(int a_option, int a_index)
	if a_index < 0
		return
	endif
	if a_option == _langOpt
		if a_index == DualSubs.GetGameLanguage()
			ShowMessage("That is the language the game is running in. Pick a different second language.", false)
			return
		endif
		DualSubs.SetSecondLanguage(a_index)
		ForcePageReset()
	elseif a_option == _modeOpt
		DualSubs.SetMode(a_index)
		SetMenuOptionValue(_modeOpt, _modeNames[a_index])
		if !DualSubs.HasModeData(a_index)
			ShowMessage("Word-by-word data for this language pair is not installed, so the normal translation is shown instead.", false)
		endif
	endif
EndEvent

Event OnOptionSelect(int a_option)
	if a_option == _aboveOpt
		bool above = !DualSubs.GetTranslationAbove()
		DualSubs.SetTranslationAbove(above)
		SetToggleOptionValue(_aboveOpt, above)
		return
	endif
	int i = 0
	while i < DualSubs.GetCategoryCount() && i < 16
		if a_option == _catOpts[i]
			bool on = !DualSubs.GetCategory(i)
			DualSubs.SetCategory(i, on)
			SetToggleOptionValue(a_option, on)
			return
		endif
		i += 1
	endWhile
EndEvent

Event OnOptionHighlight(int a_option)
	if a_option == _langOpt
		SetInfoText("The language shown next to the game's own. Change the game language itself in Steam (game Properties > Language).")
	elseif a_option == _modeOpt
		SetInfoText("Grammatically correct: the official translation.\nGloss foreign line: the translation plus the meaning of each of its words.\nWord for word: your line rendered word by word in the second language.")
	elseif a_option == _aboveOpt
		SetInfoText("Put the second language above the game's language instead of below it.")
	else
		SetInfoText("Changes apply immediately. Text already on screen updates the next time it is shown.")
	endif
EndEvent
