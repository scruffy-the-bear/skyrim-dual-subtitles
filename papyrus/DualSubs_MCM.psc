Scriptname DualSubs_MCM extends SKI_ConfigBase
{Mod Configuration Menu for Dual Language Subtitles. All state lives in DualSubs.dll.}

int _langOpt
int _modeOpt
int _aboveOpt
int _glossOpt
int _pauseOpt
int _fontOpt
int _logOpt
string[] _glossNames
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
	_glossNames = new string[2]
	_glossNames[0] = "The translation, in " + _langNames[DualSubs.GetGameLanguage()]
	_glossNames[1] = "The game line, in " + _langNames[DualSubs.GetSecondLanguage()]
EndFunction

int Function GlossIndex()
	if DualSubs.GetGlossOfGameLine()
		return 1
	endif
	return 0
EndFunction

Event OnPageReset(string a_page)
	BuildLists()
	SetCursorFillMode(TOP_TO_BOTTOM)

	AddHeaderOption("Languages")
	AddTextOption("Game language (Steam)", _langNames[DualSubs.GetGameLanguage()], OPTION_FLAG_DISABLED)
	_langOpt = AddMenuOption("Second language", _langNames[DualSubs.GetSecondLanguage()])
	_modeOpt = AddMenuOption("Translation style", _modeNames[DualSubs.GetMode()])
	int glossFlags = OPTION_FLAG_NONE
	if DualSubs.GetMode() != 1
		glossFlags = OPTION_FLAG_DISABLED
	endif
	_glossOpt = AddMenuOption("Gloss line explains", _glossNames[GlossIndex()], glossFlags)
	_aboveOpt = AddToggleOption("Show translation first", DualSubs.GetTranslationAbove())
	AddEmptyOption()
	AddHeaderOption("Reading")
	_pauseOpt = AddKeyMapOption("Pause to read", DualSubs.GetPauseKey(), OPTION_FLAG_WITH_UNMAP)
	AddEmptyOption()
	AddTextOption("Status", DualSubs.GetStatus(), OPTION_FLAG_DISABLED)
	if DualSubs.GetFontAdvice() == ""
		_fontOpt = AddTextOption("Font", "OK")
	else
		_fontOpt = AddTextOption("Font", "Needs changing")
	endif
	AddEmptyOption()
	AddHeaderOption("Troubleshooting")
	_logOpt = AddToggleOption("Detailed log", DualSubs.GetDetailedLog())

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
	elseif a_option == _glossOpt
		SetMenuDialogOptions(_glossNames)
		SetMenuDialogStartIndex(GlossIndex())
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
		string advice = DualSubs.GetFontAdvice()
		if advice != ""
			ShowMessage(advice, false)
		endif
		ForcePageReset()
	elseif a_option == _modeOpt
		DualSubs.SetMode(a_index)
		if !DualSubs.HasModeData(a_index)
			ShowMessage("Word-by-word data for this language pair is not installed, so the normal translation is shown instead.", false)
		endif
		ForcePageReset()
	elseif a_option == _glossOpt
		DualSubs.SetGlossOfGameLine(a_index == 1)
		SetMenuOptionValue(_glossOpt, _glossNames[a_index])
		if !DualSubs.HasModeData(1)
			ShowMessage("Word-by-word data for this direction is not installed, so no gloss line is shown.", false)
		endif
	endif
EndEvent

Event OnOptionKeyMapChange(int a_option, int a_keyCode, string a_conflictControl, string a_conflictName)
	if a_option != _pauseOpt
		return
	endif
	if a_conflictControl != ""
		string owner = a_conflictName
		if owner == ""
			owner = "the game"
		endif
		if !ShowMessage("This key is already used for \"" + a_conflictControl + "\" (" + owner + "). Use it anyway?", true, "$Yes", "$No")
			return
		endif
	endif
	if a_keyCode < 0
		a_keyCode = 0
	endif
	DualSubs.SetPauseKey(a_keyCode)
	SetKeyMapOptionValue(_pauseOpt, a_keyCode)
EndEvent

Event OnOptionDefault(int a_option)
	if a_option == _pauseOpt
		DualSubs.SetPauseKey(37)
		SetKeyMapOptionValue(_pauseOpt, 37)
	endif
EndEvent

Event OnOptionSelect(int a_option)
	if a_option == _fontOpt
		string advice = DualSubs.GetFontAdvice()
		if advice == ""
			advice = "The installed font can show both of your languages."
		endif
		ShowMessage(advice, false)
		return
	elseif a_option == _logOpt
		bool detailed = !DualSubs.GetDetailedLog()
		DualSubs.SetDetailedLog(detailed)
		SetToggleOptionValue(_logOpt, detailed)
		return
	endif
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
	elseif a_option == _glossOpt
		SetInfoText("Gloss foreign line style: what the third line spells out word by word.\nThe translation: each word of the translated line, in your game language.\nThe game line: each word of the game's line, in the second language.")
	elseif a_option == _fontOpt
		string advice = DualSubs.GetFontAdvice()
		if advice == ""
			SetInfoText("The installed font can show both of your languages.")
		else
			SetInfoText(advice)
		endif
	elseif a_option == _logOpt
		SetInfoText("Writes every line the mod sees to Documents\\My Games\\Skyrim Special Edition\\SKSE\\DualSubs.log. Turn it on to report a problem, then off again.")
	elseif a_option == _pauseOpt
		SetInfoText("Freezes the game, like the console's tfc 1, so you can read the subtitles. Press again to continue. Works outside menus and during conversations. Default: K.")
	else
		SetInfoText("Changes apply immediately. Text already on screen updates the next time it is shown.")
	endif
EndEvent
