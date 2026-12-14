Scriptname DualSubs Native Hidden
{Native functions provided by DualSubs.dll (SKSE plugin).}

int Function GetLanguageCount() global native
string Function GetLanguageName(int a_index) global native

int Function GetGameLanguage() global native
int Function GetSecondLanguage() global native
Function SetSecondLanguage(int a_index) global native

; 0 = Grammatically correct, 1 = Gloss foreign line, 2 = Word for word
int Function GetMode() global native
Function SetMode(int a_mode) global native
bool Function HasModeData(int a_mode) global native

bool Function GetTranslationAbove() global native
Function SetTranslationAbove(bool a_above) global native

int Function GetCategoryCount() global native
string Function GetCategoryName(int a_index) global native
bool Function GetCategory(int a_index) global native
Function SetCategory(int a_index, bool a_on) global native

string Function GetStatus() global native
