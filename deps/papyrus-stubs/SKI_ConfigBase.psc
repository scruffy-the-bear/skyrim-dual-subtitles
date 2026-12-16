scriptname SKI_ConfigBase extends SKI_QuestBase
; Compile-time stub of SkyUI's SKI_ConfigBase (signatures copied from the SkyUI SDK).
; The real script from SkyUI is used in game.
int property OPTION_FLAG_NONE = 0x00 autoReadonly
int property OPTION_FLAG_DISABLED = 0x01 autoReadonly
int property OPTION_FLAG_WITH_UNMAP = 0x04 autoReadonly
int property LEFT_TO_RIGHT = 1 autoReadonly
int property TOP_TO_BOTTOM = 2 autoReadonly
string property ModName auto
string[] property Pages auto
string property CurrentPage
	string function get()
		return ""
	endFunction
endProperty
event OnConfigInit()
endEvent
event OnConfigOpen()
endEvent
event OnPageReset(string a_page)
endEvent
event OnOptionHighlight(int a_option)
endEvent
event OnOptionSelect(int a_option)
endEvent
event OnOptionDefault(int a_option)
endEvent
event OnOptionMenuOpen(int a_option)
endEvent
event OnOptionMenuAccept(int a_option, int a_index)
endEvent
event OnOptionKeyMapChange(int a_option, int a_keyCode, string a_conflictControl, string a_conflictName)
endEvent
int function AddKeyMapOption(string a_text, int a_keyCode, int a_flags = 0)
	return 0
endFunction
function SetKeyMapOptionValue(int a_option, int a_keyCode, bool a_noUpdate = false)
endFunction
function ForcePageReset()
endFunction
function SetInfoText(string a_text)
endFunction
function SetCursorPosition(int a_position)
endFunction
function SetCursorFillMode(int a_fillMode)
endFunction
int function AddEmptyOption()
	return 0
endFunction
int function AddHeaderOption(string a_text, int a_flags = 0)
	return 0
endFunction
int function AddTextOption(string a_text, string a_value, int a_flags = 0)
	return 0
endFunction
int function AddToggleOption(string a_text, bool a_checked, int a_flags = 0)
	return 0
endFunction
int function AddMenuOption(string a_text, string a_value, int a_flags = 0)
	return 0
endFunction
function SetTextOptionValue(int a_option, string a_value, bool a_noUpdate = false)
endFunction
function SetToggleOptionValue(int a_option, bool a_checked, bool a_noUpdate = false)
endFunction
function SetMenuOptionValue(int a_option, string a_value, bool a_noUpdate = false)
endFunction
function SetMenuDialogStartIndex(int a_value)
endFunction
function SetMenuDialogDefaultIndex(int a_value)
endFunction
function SetMenuDialogOptions(string[] a_options)
endFunction
bool function ShowMessage(string a_message, bool a_withCancel = true, string a_acceptLabel = "$Accept", string a_cancelLabel = "$Cancel")
	return true
endFunction
