#pragma once

#include <memory>
#include <string>
#include <vector>

#include "document.h"
#include "file_dialog.h"

class App
{
public:
	App();
	~App();

	void Render();
	void HandleWindow();
	void OpenInitial(const std::string& path);
	void OpenDropped(const std::string& path);
	void RestoreSession();
	void RequestExit();
	bool ShouldQuit() const { return shouldQuit; }

private:
	enum class PendingMode
	{
		None,
		CloseDoc,
		CloseAll,
		Exit,
		ReloadDoc
	};

	enum class AfterSave
	{
		None,
		CloseDoc,
		CloseAll,
		Exit
	};

	enum class ThemeMode
	{
		Dark,
		Light,
		System
	};

	enum class DialogPurpose
	{
		Open,
		SaveDoc,
		ExportHtml,
		ExportPdf
	};

	struct FindState
	{
		bool open = false;
		bool showReplace = false;
		bool matchCase = false;
		bool wholeWord = false;
		bool wrap = true;
		bool useRegex = false;
		bool focusFind = false;
		bool selectFind = false;
		bool focusReplace = false;
		bool infoError = false;
		char findBuf[512] = {};
		char replaceBuf[512] = {};
		std::string info;
	};

	struct DeferredDialog
	{
		bool pending = false;
		bool save = false;
		DialogPurpose purpose = DialogPurpose::Open;
		std::string dir;
		std::string name;
		AfterSave after = AfterSave::None;
		Document* doc = nullptr;
	};

	struct GoToState
	{
		bool requested = false;
		bool open = false;
		bool focus = false;
		int line = 1;
	};

	struct MessageModal
	{
		bool requested = false;
		bool open = false;
		std::string title;
		std::string body;
	};

	struct SessionItem
	{
		std::string path;
		std::string title;
		int line = 0;
		int column = 0;
		bool dirty = false;
		std::string backup;
		TextEncoding encoding = TextEncoding::Utf8;
		bool crlf = false;
	};

	struct FindInFilesResult
	{
		std::string path;
		int line = 1;
		size_t start = 0;
		size_t length = 0;
		std::string preview;
	};

	struct FindInFilesState
	{
		bool requested = false;
		bool open = false;
		bool focusFind = false;
		bool matchCase = false;
		bool wholeWord = false;
		bool useRegex = false;
		bool includeSubdirs = true;
		bool showReplace = false;
		bool caseSensitiveFilters = false;
		char folder[1024] = {};
		char findBuf[512] = {};
		char replaceBuf[512] = {};
		char filterBuf[256] = "*";
		std::string info;
		bool infoError = false;
		std::vector<FindInFilesResult> results;
	};

	std::vector<std::unique_ptr<Document>> docs;
	int active = -1;
	int pendingSelect = -1;
	bool focusEditor = false;
	int nextUid = 1;
	int untitledCounter = 1;

	ThemeMode themeMode = ThemeMode::Dark;
	bool darkTheme = true;
	bool applyThemePending = false;
	double lastSystemThemeCheck = -100.0;
	bool showWhitespace = false;
	bool wordWrap = false;
	bool showLineNumbers = true;
	bool useSpaces = false;
	int tabSize = 4;
	int editorFontSize = 18;
	bool autoSaveEnabled = true;
	int autoSaveInterval = 30;
	bool autoCloseBrackets = true;
	bool bracketMatching = true;
	float zoom = 1.0f;
	bool fullscreenRequested = false;
	double lastAutoSaveTime = -1000.0;
	double lastBackupTime = -1000.0;
	double lastExternalCheck = -1000.0;

	bool splitEnabled = false;
	Document* splitDoc = nullptr;
	int focusPane = 0;

	FileDialog fileDialog;
	DeferredDialog deferredDialog;
	DialogPurpose dialogPurpose = DialogPurpose::Open;
	Document* dialogDoc = nullptr;
	AfterSave dialogAfter = AfterSave::None;

	bool confirmPopupOpen = false;
	PendingMode pendingMode = PendingMode::None;
	Document* pendingDoc = nullptr;

	FindState findState;
	FindInFilesState findInFiles;
	GoToState goTo;
	MessageModal errorModal;
	bool aboutRequested = false;
	bool aboutOpen = false;
	bool shortcutsRequested = false;
	bool shortcutsOpen = false;
	bool prefsRequested = false;
	bool prefsOpen = false;

	std::string statusMessage;
	int statusKind = 0;
	double statusTime = -100.0;

	std::string lastDir;
	std::vector<std::string> recentFiles;
	std::vector<SessionItem> pendingSession;
	int pendingSessionActive = 0;
	bool shouldQuit = false;
	std::string lastWindowTitle;

	Document* Active() const;
	Document* LeftDocument() const;
	int IndexOf(const Document* doc) const;
	Document* NewDocument();
	void EnsureDocument();
	void RemoveDocument(Document* doc);
	void SelectDocument(int index);
	void NextTab(int delta);
	void SetupDocumentVisuals(Document* doc);
	void ApplyEditorSettings();
	void SetDocumentLanguage(Document* doc, const std::string& languageId);
	void SetDocumentEncoding(Document* doc, TextEncoding encoding);
	void SetStatus(const std::string& message, int kind = 0);
	void EnsureSplitValid();

	Document* OpenPath(const std::string& path, bool allowReuse);
	void OpenRecent(const std::string& path);
	void AddRecent(const std::string& path);
	void RequestOpenDialog();
	void RequestSaveAs(Document* doc, AfterSave after);
	void RequestExportDialog(Document* doc, DialogPurpose purpose);
	void SaveDocument(Document* doc, AfterSave after);
	bool WriteDocument(Document* doc, const std::string& path, bool silent = false);
	void FinishAfterSave(Document* doc, AfterSave after);
	void RequestCloseDocument(Document* doc);
	void RequestReloadDocument(Document* doc);
	void ReloadDocumentFromDisk(Document* doc);
	void RefreshDiskTimestamp(Document* doc);
	void CheckExternalChanges(double now);
	void RequestCloseAll();
	void ProceedCloseAll();
	void ProceedExit();
	void HandleDiscard(Document* doc, PendingMode mode);
	AfterSave ToAfterSave(PendingMode mode) const;
	void ProcessDeferredDialog();
	void HandleDialogResult(const std::string& chosenPath);
	void ShowError(const std::string& title, const std::string& body);
	void AutoSaveTick(double now);
	bool ExportHtmlFile(Document* doc, const std::string& path);
	bool ExportPdfFile(Document* doc, const std::string& path);
	void PrintDocument(Document* doc);

	void ApplyThemeAndPalettes();
	bool ResolveDarkTheme() const;
	void ZoomBy(float delta);
	void SetZoom(float value);
	void RequestGoTo();

	void OpenFind(bool withReplace);
	void CloseFind();
	void DrawFindBar();
	bool SearchNext(bool forward);
	void ReplaceCurrent();
	void ReplaceAll();
	void OpenFindInFiles();
	void RunFindInFiles(bool replace);
	void ToggleComment(Document* doc);
	void DuplicateSelectionOrLine(Document* doc);
	void MoveSelectedLines(Document* doc, int direction);

	void HandleShortcuts();
	bool ModalActive() const;
	void DrawMainWindow();
	void DrawMenus();
	void DrawToolbar();
	void DrawTabs();
	void DrawEditorArea(float height);
	void DrawStatusBar(float height);
	void DrawModals();
	void DrawConfirmModal();
	void DrawGoToModal();
	void DrawErrorModal();
	void DrawAboutModal();
	void DrawShortcutsModal();
	void DrawPreferencesModal();
	void DrawFindInFilesModal();
	void UpdateWindowTitle();

	void LoadConfig();
	void SaveConfig();
};
