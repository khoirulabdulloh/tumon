// Tumon's window: header, tabs (Video, Guide, Settings, About), the source and the Start button, and the status; also
// the notification-area icon. The engine (cpp/src/feeder) runs on its own thread.
#pragma once

#include <windows.h>

#include <QImage>
#include <QWidget>

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../src/feeder/camera_feeder.h"
#include "settings.h"
#include "strings.h"
#include "version_compare.h"

class QAction;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QSlider;
class QStackedWidget;
class QSystemTrayIcon;
class QTabBar;

namespace tumon::ui {

class Header;
class Preview;

// The registered message a second start sends so that the first one shows its window.
UINT ShowMessageId();

class MainWindow : public QWidget {
public:
    explicit MainWindow(const Settings& settings);
    ~MainWindow() override;

    // Starts sending if the user asked for that when Tumon opens (cameras and a configured network camera only).
    void AutoStart();
    // Looks for a newer release if the user turned that on.
    void AutoCheckUpdates();
    void ShowAndRaise();

protected:
    void closeEvent(QCloseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool nativeEvent(const QByteArray& type, void* message, qintptr* result) override;

private:
    // One entry of the source list.
    struct Source {
        SourceKind kind = SourceKind::Camera;
        std::wstring label;   // shown in the list
        std::wstring device;  // screens: the device name to remember
        HMONITOR monitor = nullptr;
        HWND window = nullptr;
        int profile = -1;     // network cameras: the saved camera (index), -1 for the unconfigured entry
    };

    void Build();
    QWidget* BuildSourceCard();
    QWidget* BuildVideoPage();
    QWidget* BuildPresentationPage();
    QWidget* BuildEffectsPage();
    QWidget* BuildGuidePage();
    QWidget* BuildSettingsPage();
    QWidget* BuildAboutPage();
    void BuildTray();
    void FillTrayMenu();

    void Retranslate();
    void ApplyThemeChoice();
    void SetIcons();
    // Sizes that depend on the Windows text size; called at the start and when the setting changes.
    void FitTextSize();

    void RefreshSources();
    const Source* SelectedSource() const;
    void RememberSource(const Source& source);
    void SourceChosen();
    bool EditNetworkCamera();
    bool EditPhoneCamera();
    void UpdateSettingsButton();

    void StartSending();
    void StopSending(bool announce = true);
    void OnStatus(const FeederStatus& status);
    void OnPicture(const uint8_t* yuy2, int width, int height, int stride);
    // Spoken advice about the face's position.
    void CheckPosition();
    void OnFraming(const FramingReport& report);
    void SayPosition(const std::wstring& message, bool announce);  // empty: nothing to show
    void UpdatePositionHints();
    // The phone's camera controls on the Video tab: rebuilt when the phone offers other ones, otherwise only the
    // values change. Empty hides them.
    void UpdatePhoneControls(const std::vector<PhoneControl>& controls);
    void BuildPhoneControls(const std::vector<PhoneControl>& controls);

    bool PreviewWanted() const;
    Preview* VisiblePreview() const;
    void RefreshInsetCameras();
    // Presentation mode was switched, or its camera, corner or size changed.
    void InsetChanged(bool restart);
    void UpdateInsetControls();
    void UpdatePreview();
    std::wstring DescribeStatus() const;
    std::wstring PreviewCaption() const;
    const wchar_t* StateWord() const;
    void ShowStatus(bool announce);
    void SayStatus(const std::wstring& message, bool announce);
    void Quit();
    // Hands the effects, the name and (when paused) the cover picture to the engine.
    void ApplyFinishing();
    void ShowEffects();  // the controls show settings_
    void SetPaused(bool paused);
    // `asked` by the Check now button: the result is then said even when there is nothing new.
    void CheckForUpdates(bool asked);
    void UpdateChecked(bool asked, bool ok, const Version& latest);
    // The notice with Download, Skip and Later; waits for the window to be shown.
    void ShowUpdateNotice();

    Settings settings_;
    const Strings* text_ = &kEnglish;
    CameraFeeder feeder_;
    std::vector<Source> sources_;
    FeederStatus lastStatus_;
    FeederState shownState_ = FeederState::Stopped;
    SourceKind sendingKind_ = SourceKind::Camera;
    std::atomic<unsigned> session_{0};  // status and pictures of an earlier Start are ignored
    bool installed_ = true;
    bool sending_ = false;
    bool quitting_ = false;

    std::mutex pictureLock_;
    int pictureWidth_ = 0;  // pixels wanted for the preview, 0 when not wanted
    int pictureHeight_ = 0;
    bool picturePending_ = false;

    QWidget* content_ = nullptr;  // everything, inside a scroll area for large text on small screens
    QLabel* stepNumber_[4] = {};
    Header* header_ = nullptr;
    QTabBar* tabs_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QLabel* cameraIcon_ = nullptr;
    QLabel* sourceLabel_ = nullptr;
    QComboBox* combo_ = nullptr;
    QPushButton* network_ = nullptr;
    QPushButton* refresh_ = nullptr;
    QPushButton* start_ = nullptr;
    QLabel* previewIcon_ = nullptr;
    QLabel* previewLabel_ = nullptr;
    QCheckBox* showPreview_ = nullptr;
    Preview* preview_ = nullptr;
    QPushButton* positionCheck_ = nullptr;
    QCheckBox* positionKeep_ = nullptr;
    QLabel* positionText_ = nullptr;
    ULONGLONG quietUntil_ = 0;  // the camera going on and off for a position check is not announced
    QWidget* phoneBox_ = nullptr;       // the phone's camera controls; hidden unless the phone sent some
    QLabel* phoneHeading_ = nullptr;
    QWidget* phoneControls_ = nullptr;  // made again whenever the phone offers other controls
    std::vector<PhoneControl> phoneShown_;
    Preview* insetPreview_ = nullptr;
    QLabel* insetPreviewLabel_ = nullptr;
    QCheckBox* insetEnable_ = nullptr;
    QLabel* insetCameraLabel_ = nullptr;
    QComboBox* insetCamera_ = nullptr;
    QCheckBox* insetCutout_ = nullptr;
    QLabel* insetCornerLabel_ = nullptr;
    QRadioButton* corner_[4] = {};
    QLabel* insetSizeLabel_ = nullptr;
    QRadioButton* size_[3] = {};
    QLabel* insetNote_ = nullptr;
    bool sendingInset_ = false;  // what is being sent has the camera in a corner
    QLabel* stepTitle_[4] = {};
    QLabel* stepText_[4] = {};
    QLabel* tipsTitle_ = nullptr;
    QLabel* tips_ = nullptr;
    QPushButton* trouble_ = nullptr;
    QLabel* general_ = nullptr;
    QLabel* languageLabel_ = nullptr;
    QComboBox* language_ = nullptr;
    QLabel* themeLabel_ = nullptr;
    QRadioButton* themeButton_[3] = {};
    QLabel* background_ = nullptr;
    QCheckBox* autoStart_ = nullptr;
    QCheckBox* runAtLogin_ = nullptr;
    QLabel* closeNote_ = nullptr;
    QPushButton* exit_ = nullptr;
    QLabel* updates_ = nullptr;
    QCheckBox* checkUpdates_ = nullptr;
    QLabel* updateNote_ = nullptr;
    QPushButton* checkNow_ = nullptr;
    QLabel* updateResult_ = nullptr;
    std::thread updateThread_;
    bool updateBusy_ = false;
    bool updatePending_ = false;  // a newer release was found and its notice has not been shown yet
    Version newVersion_{};
    QLabel* aboutLabel_ = nullptr;
    QPlainTextEdit* about_ = nullptr;
    QPushButton* link_[3] = {};
    Preview* effectsPreview_ = nullptr;
    QLabel* effectsPreviewLabel_ = nullptr;
    QCheckBox* mirror_ = nullptr;
    QCheckBox* flip_ = nullptr;
    QLabel* rotateLabel_ = nullptr;
    QRadioButton* rotate_[4] = {};
    QLabel* sliderLabel_[6] = {};
    QSlider* slider_[6] = {};
    QLabel* sliderValue_[6] = {};
    QCheckBox* lowLight_ = nullptr;
    QLabel* nameLabel_ = nullptr;
    QLineEdit* name_ = nullptr;
    QPushButton* reset_ = nullptr;
    QLabel* effectsHint_ = nullptr;
    QLabel* backgroundLabel_ = nullptr;
    QComboBox* background_choice_ = nullptr;
    QPushButton* choosePicture_ = nullptr;
    std::wstring pictureLoaded_;  // the path the next two belong to
    std::vector<uint8_t> picturePixels_;  // YUY2 1280x720, empty if the file cannot be read
    QPushButton* pause_ = nullptr;
    bool paused_ = false;  // never remembered: a restart starts unpaused and stopped
    QLabel* dot_ = nullptr;
    QLabel* stateWord_ = nullptr;
    QLabel* status_ = nullptr;

    QSystemTrayIcon* tray_ = nullptr;
    QMenu* trayMenu_ = nullptr;
};

}  // namespace tumon::ui
