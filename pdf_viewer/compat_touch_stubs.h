#pragma once
// Isolated Android/QML touchui compile-time stubs (unused on desktop).

class QQuickWidget : public QWidget {
public:
    QQuickWidget(QWidget* parent = nullptr) : QWidget(parent) {}
};

class TouchTextEdit : public QWidget {
public:
    static inline void* confirmed = nullptr;
    static inline void* cancelled = nullptr;
    QString text() const { return QString(); }
    void setText(const QString&) {}
    template<typename... Args>
    TouchTextEdit(Args&&...) {}
    template<typename... Args>
    void set_text(Args&&...) {}
};

class TouchSlider : public QWidget {
public:
    static inline void* itemSelected = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args> TouchSlider(Args&&...) {}
};
class TouchConfigMenu : public QWidget { public: template<typename... Args> TouchConfigMenu(Args&&...) {} };

class TouchCheckbox : public QWidget {
public:
    static inline void* itemSelected = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args> TouchCheckbox(Args&&...) {}
};

class TouchListView : public QWidget {
public:
    QSortFilterProxyModel* proxy_model = nullptr;
    static inline void* itemSelected = nullptr;
    static inline void* itemDeleted = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args>
    TouchListView(Args&&...) {
        proxy_model = new QSortFilterProxyModel();
    }
    void update_model() {}
};

class TouchCopyOptions : public QWidget {
public:
    static inline void* copyClicked = nullptr;
    static inline void* searchClicked = nullptr;
    static inline void* scholarClicked = nullptr;
    static inline void* googleClicked = nullptr;
    static inline void* highlightClicked = nullptr;
    static inline void* downloadClicked = nullptr;
    static inline void* smartJumpClicked = nullptr;
    template<typename... Args> TouchCopyOptions(Args&&...) {}
};

class TouchRectangleSelectUI : public QWidget {
public:
    static inline void* rectangleSelected = nullptr;
    template<typename... Args> TouchRectangleSelectUI(Args&&...) {}
};

class TouchRangeSelectUI : public QWidget {
public:
    static inline void* rangeSelected = nullptr;
    static inline void* rangeCanceled = nullptr;
    template<typename... Args> TouchRangeSelectUI(Args&&...) {}
};

class TouchPageSelector : public QWidget {
public:
    static inline void* pageSelected = nullptr;
    template<typename... Args> TouchPageSelector(Args&&...) {}
};

class TouchMainMenu : public QWidget {
public:
    static inline void* fullscreenClicked = nullptr;
    static inline void* selectTextClicked = nullptr;
    static inline void* openNewDocClicked = nullptr;
    static inline void* openPrevDocClicked = nullptr;
    static inline void* highlightsClicked = nullptr;
    static inline void* tocClicked = nullptr;
    static inline void* bookmarksClicked = nullptr;
    static inline void* hintClicked = nullptr;
    static inline void* commandsClicked = nullptr;
    static inline void* drawingModeClicked = nullptr;
    static inline void* settingsClicked = nullptr;
    static inline void* rulerModeClicked = nullptr;
    static inline void* searchClicked = nullptr;
    static inline void* addBookmarkClicked = nullptr;
    static inline void* portalClicked = nullptr;
    static inline void* deletePortalClicked = nullptr;
    static inline void* globalBookmarksClicked = nullptr;
    static inline void* globalHighlightsClicked = nullptr;
    static inline void* ttsClicked = nullptr;
    static inline void* horizontalLockClicked = nullptr;
    static inline void* darkColorschemeClicked = nullptr;
    static inline void* lightColorschemeClicked = nullptr;
    static inline void* customColorschemeClicked = nullptr;
    static inline void* downloadPaperClicked = nullptr;
    static inline void* fitToPageWidthClicked = nullptr;
    static inline void* gotoPageClicked = nullptr;
    template<typename... Args> TouchMainMenu(Args&&...) {}
};

class TouchSearchButtons : public QWidget {
public:
    static inline void* nextPressed = nullptr;
    static inline void* previousPressed = nullptr;
    static inline void* initialPressed = nullptr;
    template<typename... Args> TouchSearchButtons(Args&&...) {}
};

class TouchDeleteButton : public QWidget { public: template<typename... Args> TouchDeleteButton(Args&&...) {} };

class TouchHighlightButtons : public QWidget {
public:
    TouchHighlightButtons* highlight_buttons = this;
    static inline void* deletePressed = nullptr;
    static inline void* editPressed = nullptr;
    static inline void* changeColorPressed = nullptr;
    template<typename... Args>
    TouchHighlightButtons(Args&&...) {}
    void setHighlightType(char) {}
    void setHighlightType(int) {}
};

class TouchAudioButtons : public QWidget {
public:
    static inline void* playPressed = nullptr;
    static inline void* stopPressed = nullptr;
    static inline void* pausePressed = nullptr;
    static inline void* rateChanged = nullptr;
    void set_rate(float) {}
    void set_rate(double) {}
    void set_playing() {}
    void set_paused(bool = true) {}
    template<typename... Args>
    TouchAudioButtons(Args&&...) {}
};

class TouchDrawControls : public QWidget {
public:
    TouchDrawControls* controls_ui = this;
    static inline void* exitDrawModePressed = nullptr;
    static inline void* changeColorPressed = nullptr;
    static inline void* enablePenDrawModePressed = nullptr;
    static inline void* screenshotPressed = nullptr;
    static inline void* saveScratchpadPressed = nullptr;
    static inline void* loadScratchpadPressed = nullptr;
    static inline void* movePressed = nullptr;
    static inline void* toggleScratchpadPressed = nullptr;
    static inline void* disablePenDrawModePressed = nullptr;
    static inline void* eraserPressed = nullptr;
    static inline void* penSizeChanged = nullptr;
    template<typename... Args>
    TouchDrawControls(Args&&...) {}
    void set_scratchpad_mode(bool) {}
    void set_pen_size(float) {}
};

class TouchMacroEditor : public QWidget {
public:
    static inline void* macroConfirmed = nullptr;
    static inline void* canceled = nullptr;
    template<typename... Args> TouchMacroEditor(Args&&...) {}
};

class TouchGenericButtons : public QWidget {
public:
    static inline void* buttonPressed = nullptr;
    template<typename... Args>
    TouchGenericButtons(Args&&...) {}
};

class TouchMarkSelector : public QWidget {
public:
    static inline void* onMarkSelected = nullptr;
    template<typename... Args> TouchMarkSelector(Args&&...) {}
};

class TouchSettings : public QWidget { public: template<typename... Args> TouchSettings(Args&&...) {} };

inline QWidget* focusWidget() { return nullptr; }

void split_root_file(std::string path, std::string& out_root, std::string& out_partial);

inline void split_root_file(const QString& path, QString& out_root, QString& out_partial) {
    std::string r, p;
    ::split_root_file(path.toStdString(), r, p);
    out_root = QString::fromStdString(r);
    out_partial = QString::fromStdString(p);
}

class NullTextToSpeechHandler;
using QtTextToSpeechHandler = NullTextToSpeechHandler;
