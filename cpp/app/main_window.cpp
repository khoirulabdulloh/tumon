#include "main_window.h"

#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QStyleHints>
#include <QSystemTrayIcon>
#include <QTabBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "../src/feeder/face_finder.h"
#include "../src/feeder/phone_finder.h"
#include "../src/feeder/phone_protocol.h"
#include "../src/feeder/phone_source.h"
#include "../src/feeder/phone_usb.h"
#include "../src/feeder/pip.h"
#include "../src/feeder/rtsp_source.h"
#include "../src/feeder/rtsp_url.h"
#include "../src/feeder/screen_capture.h"
#include "../src/feeder/segmenter.h"
#include "../src/source/yuy2_scaler.h"
#include "resource.h"
#include "text_scale.h"
#include "theme.h"
#include "update_check.h"
#include "widgets.h"

namespace tumon::ui {

namespace {

constexpr int kVideoTab = 0;
constexpr int kPresentationTab = 1;
constexpr int kEffectsTab = 2;
constexpr int kSettingsTab = 4;
constexpr int kTabs = 6;

// This build's version; TUMON_PRETEND_VERSION ("X.Y.Z") replaces it to try the update notice.
Version ThisVersion() {
    Version version{};
    const QByteArray pretend = qgetenv("TUMON_PRETEND_VERSION");
    if (!ParseVersion(pretend.toStdString(), &version)) ParseVersion(TUMON_VERSION_STRING, &version);
    return version;
}
const char* kRepository = "https://github.com/khoirulabdulloh/tumon";

// strings.h marks shortcuts with "&" and breaks lines with "\r\n"; Qt understands the first and wants "\n".
QString T(const wchar_t* text) { return QString::fromWCharArray(text).remove('\r'); }
QString T(const std::wstring& text) { return T(text.c_str()); }
// The same text where "&" would not be understood (tooltips, announcements, window titles).
QString Plain(const std::wstring& text) { return T(text).remove('&'); }

std::string Utf8(const std::wstring& text) { return QString::fromStdWString(text).toStdString(); }

const Strings* ChooseLanguage(const std::wstring& setting) {
    if (setting == L"id") return &kIndonesian;
    if (setting == L"en") return &kEnglish;
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_INDONESIAN ? &kIndonesian : &kEnglish;
}

QFrame* Card() {
    auto* frame = new QFrame;
    frame->setObjectName("card");
    return frame;
}

QLabel* Heading() {
    auto* label = new QLabel;
    label->setObjectName("heading");
    return label;
}

// Text that keyboard and screen-reader users can reach and read.
QLabel* Readable() { return new ReadableLabel; }

// A group of radio buttons is one stop for the Tab key, on the chosen one; the arrow keys then move and choose.
void TabToChosen(QButtonGroup* group) {
    auto follow = [group] {
        for (QAbstractButton* button : group->buttons()) button->setFocusPolicy(button->isChecked() ? Qt::TabFocus : Qt::NoFocus);
    };
    QObject::connect(group, &QButtonGroup::idToggled, group, [follow](int, bool checked) {
        if (checked) follow();
    });
    follow();
}

// A real camera, a network camera or the phone: camera pictures (effects, background, position hints).
bool IsCameraPicture(SourceKind kind) {
    return kind == SourceKind::Camera || kind == SourceKind::Network || kind == SourceKind::Phone;
}

}  // namespace

UINT ShowMessageId() {
    static const UINT id = RegisterWindowMessageW(L"Tumon.ShowMainWindow");
    return id;
}

MainWindow::MainWindow(const Settings& settings) : settings_(settings) {
    text_ = ChooseLanguage(settings_.language);
    Build();
    BuildTray();
    ApplyThemeChoice();
    RefreshSources();
    Retranslate();
    FitTextSize();
    const QSize room = screen()->availableGeometry().size() - QSize(16, 48);
    resize((QSizeF(800, 690) * TextScale()).toSize().boundedTo(room));
    winId();  // the native window exists even when starting hidden, so a second start can reach it
    // Follow Windows when it switches between light and dark.
    connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (settings_.theme == L"system") QTimer::singleShot(0, this, [this] { SetIcons(); ApplyThemeChoice(); });
    });
    // Follow the Windows text size. The event arrives on another thread.
    QPointer<MainWindow> self(this);
    WatchTextScale([self] {
        QMetaObject::invokeMethod(qApp, [self] {
            if (!self) return;
            self->ApplyThemeChoice();
            self->FitTextSize();
        }, Qt::QueuedConnection);
    });
}

void MainWindow::FitTextSize() {
    const int circle = qRound(26 * TextScale());
    for (QLabel* number : stepNumber_) number->setFixedSize(circle, circle);
    // As small as the contents, but never larger than the screen: beyond that the scroll bars appear.
    content_->layout()->activate();
    const QSize room = screen()->availableGeometry().size() - QSize(16, 48);
    setMinimumSize(content_->minimumSizeHint().boundedTo(room));
}

MainWindow::~MainWindow() {
    sending_ = false;
    feeder_.Stop();  // before the widgets the callbacks use are gone
    if (updateThread_.joinable()) updateThread_.join();  // it gives up after a few seconds
}

// ------------------------------------------------------------------------------------------ building

void MainWindow::Build() {
    setObjectName("page");
    setAttribute(Qt::WA_StyledBackground);
    setWindowTitle("Tumon");
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    content_ = new QWidget;
    content_->setObjectName("page");
    content_->setAttribute(Qt::WA_StyledBackground);
    auto* all = new QVBoxLayout(content_);
    outer->addWidget(new FitScroll(content_));
    all->setContentsMargins(0, 0, 0, 12);
    all->setSpacing(8);
    all->addWidget(header_ = new Header);

    auto* body = new QVBoxLayout;
    body->setContentsMargins(12, 0, 12, 0);
    body->setSpacing(10);
    all->addLayout(body, 1);

    tabs_ = new QTabBar;
    tabs_->setExpanding(false);
    tabs_->setDrawBase(false);
    tabs_->setIconSize(QSize(18, 18));
    for (int i = 0; i < kTabs; ++i) tabs_->addTab(QString());
    body->addWidget(tabs_);
    body->addWidget(BuildSourceCard());

    pages_ = new QStackedWidget;
    pages_->addWidget(BuildVideoPage());
    pages_->addWidget(BuildPresentationPage());
    pages_->addWidget(BuildEffectsPage());
    pages_->addWidget(BuildGuidePage());
    pages_->addWidget(BuildSettingsPage());
    pages_->addWidget(BuildAboutPage());
    body->addWidget(pages_, 1);

    auto* statusCard = Card();
    auto* row = new QHBoxLayout(statusCard);
    row->setContentsMargins(14, 8, 14, 8);
    row->setSpacing(8);
    dot_ = new QLabel;
    dot_->setFixedSize(12, 12);
    stateWord_ = Heading();
    status_ = Readable();
    row->addWidget(dot_);
    row->addWidget(stateWord_);
    row->addSpacing(14);
    row->addWidget(status_, 1);
    pause_ = new QPushButton;
    row->addWidget(pause_);
    connect(pause_, &QPushButton::clicked, this, [this] { SetPaused(!paused_); });
    statusCard->setMinimumHeight(58);
    body->addWidget(statusCard);

    connect(tabs_, &QTabBar::currentChanged, this, [this](int index) {
        pages_->setCurrentIndex(index);
        UpdatePreview();
    });
    // Take keyboard focus from the Tab key only, not from a mouse click: the focus outline then shows for keyboard
    // users, who need it, and not after clicking.
    tabs_->setFocusPolicy(Qt::TabFocus);
    for (QAbstractButton* button : findChildren<QAbstractButton*>()) button->setFocusPolicy(Qt::TabFocus);
    for (QButtonGroup* group : findChildren<QButtonGroup*>()) TabToChosen(group);
    auto changeTab = [this](int step) { tabs_->setCurrentIndex((tabs_->currentIndex() + step + kTabs) % kTabs); };
    connect(new QShortcut(QKeySequence("Ctrl+Tab"), this), &QShortcut::activated, this, [changeTab] { changeTab(1); });
    connect(new QShortcut(QKeySequence("Ctrl+Shift+Tab"), this), &QShortcut::activated, this, [changeTab] { changeTab(-1); });
    connect(new QShortcut(QKeySequence(Qt::Key_F5), this), &QShortcut::activated, this, [this] { RefreshSources(); });
}

QWidget* MainWindow::BuildSourceCard() {
    auto* card = Card();
    auto* grid = new QGridLayout(card);
    grid->setContentsMargins(14, 12, 14, 12);
    grid->setHorizontalSpacing(10);
    auto* beside = new QVBoxLayout;
    cameraIcon_ = new QLabel;
    cameraIcon_->setAlignment(Qt::AlignCenter);
    sourceLabel_ = Heading();
    sourceLabel_->setAlignment(Qt::AlignCenter);
    beside->addWidget(cameraIcon_);
    beside->addWidget(sourceLabel_);
    grid->addLayout(beside, 0, 0, 2, 1);
    combo_ = new QComboBox;
    combo_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);  // long window titles must not widen
    combo_->setMinimumContentsLength(16);
    combo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    sourceLabel_->setBuddy(combo_);
    network_ = new QPushButton;
    refresh_ = new QPushButton;
    start_ = new QPushButton;
    start_->setObjectName("primary");
    for (QPushButton* button : {refresh_, start_}) button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    refresh_->setMinimumWidth(130);
    start_->setMinimumWidth(116);
    grid->addWidget(combo_, 0, 1);
    grid->addWidget(network_, 1, 1);
    grid->addWidget(refresh_, 0, 2, 2, 1);
    grid->addWidget(start_, 0, 3, 2, 1);
    grid->setColumnStretch(1, 1);
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);

    connect(combo_, &QComboBox::currentIndexChanged, this, [this] { SourceChosen(); });
    connect(refresh_, &QPushButton::clicked, this, [this] { RefreshSources(); });
    connect(start_, &QPushButton::clicked, this, [this] { sending_ ? StopSending() : StartSending(); });
    connect(network_, &QPushButton::clicked, this, [this] {
        // One button for the network camera's and the phone's settings, following the chosen source. A change takes
        // effect at once if that source is being sent.
        const bool phone = SelectedSource() && SelectedSource()->kind == SourceKind::Phone;
        if (phone) {
            if (EditPhoneCamera() && sending_ && sendingKind_ == SourceKind::Phone) {
                if (settings_.phoneAddress.empty()) StopSending();
                else StartSending();
            }
        } else if (EditNetworkCamera()) {
            const bool wasSending = sending_ && sendingKind_ == SourceKind::Network;
            RefreshSources();  // names may have changed, or cameras been added or deleted
            if (wasSending) {
                if (!ChosenNetworkProfile(settings_)) StopSending();
                else StartSending();
            }
        }
    });
    return card;
}

QWidget* MainWindow::BuildVideoPage() {
    auto* card = Card();
    auto* layout = new QVBoxLayout(card);
    auto* top = new QHBoxLayout;
    previewIcon_ = new QLabel;
    previewLabel_ = Heading();
    showPreview_ = new QCheckBox;
    showPreview_->setChecked(settings_.showPreview);
    top->addWidget(previewIcon_);
    top->addWidget(previewLabel_);
    top->addStretch(1);
    top->addWidget(showPreview_);
    layout->addLayout(top);
    layout->addWidget(preview_ = new Preview, 1);
    // Where the face is, in words.
    auto* position = new QHBoxLayout;
    positionCheck_ = new QPushButton;
    positionKeep_ = new QCheckBox;
    positionKeep_->setChecked(settings_.positionHints);
    positionText_ = Readable();
    positionText_->setVisible(false);
    position->addWidget(positionCheck_);
    position->addWidget(positionKeep_);
    position->addSpacing(8);
    position->addWidget(positionText_, 1);
    position->addStretch(0);
    layout->addLayout(position);
    positionCheck_->setVisible(FaceFinder::Supported());
    positionKeep_->setVisible(FaceFinder::Supported());
    // The phone's camera controls, while a phone app that offers them is sending.
    phoneBox_ = new QWidget;
    auto* phoneLayout = new QVBoxLayout(phoneBox_);
    phoneLayout->setContentsMargins(0, 4, 0, 0);
    phoneLayout->addWidget(phoneHeading_ = Heading());
    phoneBox_->setVisible(false);
    layout->addWidget(phoneBox_);
    connect(positionCheck_, &QPushButton::clicked, this, [this] { CheckPosition(); });
    connect(positionKeep_, &QCheckBox::toggled, this, [this](bool on) {
        settings_.positionHints = on;
        SaveSettings(settings_);
        UpdatePositionHints();
        const bool camera = IsCameraPicture(sendingKind_);
        std::wstring note;  // why nothing will be heard yet
        if (on && !sending_) note = text_->positionNeedStart;
        else if (on && !camera) note = text_->positionCameraOnly;
        else if (on && !PreviewWanted() && lastStatus_.consumers <= 0) note = text_->positionWaiting;
        SayPosition(note, true);
    });
    connect(showPreview_, &QCheckBox::toggled, this, [this](bool on) {
        settings_.showPreview = on;
        SaveSettings(settings_);
        UpdatePreview();
    });
    return card;
}

// How a phone control's value is shown beside its slider: zoom as "1.5x", exposure with its sign.
static QString PhoneValueText(PhoneControlId id, int value) {
    if (id == PhoneControlId::Zoom) return QString::number(value / 100.0, 'f', 1) + QStringLiteral("x");
    if (id == PhoneControlId::Exposure && value > 0) return QStringLiteral("+") + QString::number(value);
    return QString::number(value);
}

// The phone's camera controls (docs/phone-protocol.md, version 3). Each change goes to the phone at once; the phone
// answers with its list, which then only updates the values shown.
void MainWindow::BuildPhoneControls(const std::vector<PhoneControl>& controls) {
    const Strings& t = *text_;
    delete phoneControls_;
    phoneControls_ = new QWidget;
    auto* grid = new QGridLayout(phoneControls_);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setColumnStretch(1, 1);
    int row = 0;
    auto send = [this](PhoneControlId id, int value) { feeder_.SetPhoneControl(id, value); };
    auto labelled = [&](const wchar_t* text, QWidget* control, QLabel* value = nullptr) {
        auto* label = new QLabel(T(text));
        label->setBuddy(control);
        control->setAccessibleName(Plain(text));
        grid->addWidget(label, row, 0);
        grid->addWidget(control, row, 1);
        if (value) grid->addWidget(value, row, 2);
        ++row;
    };
    auto slider = [&](const PhoneControl& c, int step) {
        auto* s = new QSlider(Qt::Horizontal);
        s->setRange(c.minimum, c.maximum);
        s->setSingleStep(step);
        s->setPageStep(step * 5);
        s->setValue(c.value);
        s->setProperty("phoneControl", static_cast<int>(c.id));
        return s;
    };
    for (const PhoneControl& c : controls) {
        switch (c.id) {
            case PhoneControlId::Camera:
            case PhoneControlId::WhiteBalance: {
                auto* box = new QComboBox;
                if (c.id == PhoneControlId::Camera) {
                    box->addItems({T(t.phoneCameraBack), T(t.phoneCameraFront)});
                } else {
                    for (const wchar_t* name : t.phoneWhiteBalances) box->addItem(T(name));
                }
                while (box->count() > c.maximum + 1) box->removeItem(box->count() - 1);
                box->setCurrentIndex(c.value);
                box->setProperty("phoneControl", static_cast<int>(c.id));
                const PhoneControlId id = c.id;
                connect(box, &QComboBox::activated, this, [send, id](int index) { send(id, index); });
                labelled(c.id == PhoneControlId::Camera ? t.phoneControlCamera : t.phoneControlWhiteBalance, box);
                break;
            }
            case PhoneControlId::Torch:
            case PhoneControlId::Autofocus: {
                auto* box = new QCheckBox(T(c.id == PhoneControlId::Torch ? t.phoneControlTorch : t.phoneControlAutofocus));
                box->setFocusPolicy(Qt::TabFocus);
                box->setChecked(c.value != 0);
                box->setProperty("phoneControl", static_cast<int>(c.id));
                const PhoneControlId id = c.id;
                connect(box, &QCheckBox::clicked, this, [send, id](bool on) { send(id, on ? 1 : 0); });
                grid->addWidget(box, row++, 0, 1, 3);
                break;
            }
            case PhoneControlId::Zoom:
            case PhoneControlId::Focus:
            case PhoneControlId::Exposure: {
                auto* s = slider(c, c.id == PhoneControlId::Zoom ? 10 : c.id == PhoneControlId::Focus ? 5 : 1);
                auto* value = new QLabel(PhoneValueText(c.id, c.value));
                value->setMinimumWidth(48);
                value->setProperty("phoneValue", static_cast<int>(c.id));
                const PhoneControlId id = c.id;
                connect(s, &QSlider::valueChanged, this, [send, id, value](int v) {
                    value->setText(PhoneValueText(id, v));
                    send(id, v);
                });
                labelled(c.id == PhoneControlId::Zoom    ? t.phoneControlZoom
                         : c.id == PhoneControlId::Focus ? t.phoneControlFocus
                                                         : t.phoneControlExposure,
                         s, value);
                break;
            }
        }
    }
    phoneBox_->layout()->addWidget(phoneControls_);
}

void MainWindow::UpdatePhoneControls(const std::vector<PhoneControl>& controls) {
    bool sameKinds = controls.size() == phoneShown_.size();
    for (size_t i = 0; sameKinds && i < controls.size(); ++i) {
        sameKinds = controls[i].id == phoneShown_[i].id && controls[i].minimum == phoneShown_[i].minimum &&
                    controls[i].maximum == phoneShown_[i].maximum;
    }
    if (!sameKinds || !phoneControls_) BuildPhoneControls(controls);
    for (const PhoneControl& c : controls) {
        QSlider* slider = nullptr;
        for (QWidget* w : phoneControls_->findChildren<QWidget*>()) {
            if (w->property("phoneControl").toInt() != static_cast<int>(c.id)) continue;
            QSignalBlocker quiet(w);  // showing the phone's value is not a change to send back
            if (auto* s = qobject_cast<QSlider*>(w)) {
                slider = s;
                if (!s->isSliderDown()) s->setValue(c.value);  // not while the user drags it
            } else if (auto* b = qobject_cast<QComboBox*>(w)) {
                b->setCurrentIndex(c.value);
            } else if (auto* b = qobject_cast<QCheckBox*>(w)) {
                b->setChecked(c.value != 0);
            }
        }
        for (QLabel* l : phoneControls_->findChildren<QLabel*>()) {
            if (slider && l->property("phoneValue").toInt() == static_cast<int>(c.id)) {
                l->setText(PhoneValueText(c.id, slider->value()));
            }
        }
    }
    phoneShown_ = controls;
    phoneHeading_->setText(T(text_->phoneControlsHeading));
    phoneBox_->setVisible(!controls.empty());
}

// A camera in a corner of a screen, window or network picture, as meeting programs show a presenter.
QWidget* MainWindow::BuildPresentationPage() {
    auto* card = Card();
    auto* layout = new QHBoxLayout(card);
    layout->setSpacing(16);

    auto* left = new QVBoxLayout;
    insetPreviewLabel_ = Heading();
    left->addWidget(insetPreviewLabel_);
    left->addWidget(insetPreview_ = new Preview, 1);
    layout->addLayout(left, 3);

    auto* right = new QVBoxLayout;
    right->setSpacing(6);
    insetEnable_ = new QCheckBox;
    insetEnable_->setChecked(settings_.presentation);
    insetCameraLabel_ = new QLabel;
    insetCamera_ = new QComboBox;
    insetCamera_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    insetCamera_->setMinimumContentsLength(14);
    insetCameraLabel_->setBuddy(insetCamera_);
    right->addWidget(insetEnable_);
    right->addWidget(insetCameraLabel_);
    right->addWidget(insetCamera_);
    insetCutout_ = new QCheckBox;
    insetCutout_->setChecked(settings_.insetCutout);
    insetCutout_->setVisible(Segmenter::Supported());
    right->addWidget(insetCutout_);
    connect(insetCutout_, &QCheckBox::toggled, this, [this](bool on) {
        settings_.insetCutout = on;
        SaveSettings(settings_);
        ApplyFinishing();
        if (sending_) ShowStatus(false);
    });

    insetCornerLabel_ = Heading();
    right->addSpacing(6);
    right->addWidget(insetCornerLabel_);
    auto* corners = new QGridLayout;  // laid out like the corners themselves
    auto* cornerGroup = new QButtonGroup(this);
    for (int i = 0; i < 4; ++i) {
        corner_[i] = new QRadioButton;
        corner_[i]->setObjectName("segment");
        cornerGroup->addButton(corner_[i], i);
        corners->addWidget(corner_[i], i / 2, i % 2);
    }
    corner_[settings_.insetCorner]->setChecked(true);
    right->addLayout(corners);

    insetSizeLabel_ = Heading();
    right->addSpacing(6);
    right->addWidget(insetSizeLabel_);
    auto* sizes = new QHBoxLayout;
    auto* sizeGroup = new QButtonGroup(this);
    for (int i = 0; i < 3; ++i) {
        size_[i] = new QRadioButton;
        size_[i]->setObjectName("segment");
        sizeGroup->addButton(size_[i], i);
        sizes->addWidget(size_[i]);
    }
    size_[settings_.insetSize]->setChecked(true);
    right->addLayout(sizes);

    insetNote_ = Readable();
    right->addSpacing(6);
    right->addWidget(insetNote_);
    right->addStretch(1);
    layout->addLayout(right, 2);

    connect(insetEnable_, &QCheckBox::toggled, this, [this](bool on) {
        settings_.presentation = on;
        SaveSettings(settings_);
        InsetChanged(true);
    });
    connect(insetCamera_, &QComboBox::currentIndexChanged, this, [this] {
        settings_.insetCamera = insetCamera_->currentText().toStdWString();
        SaveSettings(settings_);
        InsetChanged(true);
    });
    connect(cornerGroup, &QButtonGroup::idClicked, this, [this](int id) {
        settings_.insetCorner = id;
        SaveSettings(settings_);
        InsetChanged(false);
    });
    connect(sizeGroup, &QButtonGroup::idClicked, this, [this](int id) {
        settings_.insetSize = id;
        SaveSettings(settings_);
        InsetChanged(false);
    });
    return card;
}

void MainWindow::RefreshInsetCameras() {
    const QSignalBlocker quiet(insetCamera_);
    insetCamera_->clear();
    for (const std::wstring& name : ListSourceCameras()) insetCamera_->addItem(QString::fromStdWString(name));
    const std::wstring& wanted = settings_.insetCamera.empty() ? settings_.camera : settings_.insetCamera;
    const int index = insetCamera_->findText(QString::fromStdWString(wanted));
    insetCamera_->setCurrentIndex(index >= 0 ? index : (insetCamera_->count() ? 0 : -1));
}

void MainWindow::InsetChanged(bool restart) {
    feeder_.SetInsetLayout(static_cast<Corner>(settings_.insetCorner), static_cast<InsetSize>(settings_.insetSize));
    // Adding, removing or changing the camera starts the same source again. Moving it does not.
    if (restart && sending_ && sendingKind_ != SourceKind::Camera) {
        StartSending();
    } else if (sending_) {
        ShowStatus(false);
    }
    UpdateInsetControls();
    UpdatePreview();
}

void MainWindow::UpdateInsetControls() {
    const bool on = settings_.presentation;
    insetCamera_->setEnabled(on);
    insetCutout_->setEnabled(on);
    for (QRadioButton* button : corner_) button->setEnabled(on);
    for (QRadioButton* button : size_) button->setEnabled(on);
    const bool cameraSource = SelectedSource() && SelectedSource()->kind == SourceKind::Camera;
    insetNote_->setText(T(on && cameraSource ? text_->insetNeedsScreen : text_->insetHint));
    insetNote_->setAccessibleName(insetNote_->text());
    insetPreview_->SetGuide(on && !cameraSource && !sending_, Plain(text_->insetGuide), settings_.insetCorner, settings_.insetSize);
}

// Mirror, turn, zoom, colour and a name, with the picture beside them.
QWidget* MainWindow::BuildEffectsPage() {
    auto* card = Card();
    auto* layout = new QHBoxLayout(card);
    layout->setSpacing(16);

    auto* left = new QVBoxLayout;
    effectsPreviewLabel_ = Heading();
    left->addWidget(effectsPreviewLabel_);
    left->addWidget(effectsPreview_ = new Preview, 1);
    // Behind the person: a list and, for a picture, a button.
    auto* behind = new QHBoxLayout;
    backgroundLabel_ = new QLabel;
    background_choice_ = new QComboBox;
    background_choice_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    background_choice_->setMinimumContentsLength(10);
    for (int i = 0; i < 8; ++i) background_choice_->addItem(QString());
    background_choice_->setCurrentIndex(settings_.background);
    backgroundLabel_->setBuddy(background_choice_);
    choosePicture_ = new QPushButton;
    behind->addWidget(backgroundLabel_);
    behind->addWidget(background_choice_, 1);
    behind->addWidget(choosePicture_);
    left->addLayout(behind);
    for (QWidget* widget : {static_cast<QWidget*>(backgroundLabel_), static_cast<QWidget*>(background_choice_),
                            static_cast<QWidget*>(choosePicture_)}) {
        widget->setVisible(Segmenter::Supported());
    }
    choosePicture_->setEnabled(settings_.background == 7);
    connect(background_choice_, &QComboBox::currentIndexChanged, this, [this](int index) {
        settings_.background = index;
        choosePicture_->setEnabled(index == 7);
        SaveSettings(settings_);
        ApplyFinishing();
        if (sending_) ShowStatus(false);
    });
    connect(choosePicture_, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, Plain(text_->choosePicture),
                                                          QString::fromStdWString(settings_.backgroundPicture),
                                                          T(text_->pictureFilter));
        if (path.isEmpty()) return;
        settings_.backgroundPicture = path.toStdWString();
        pictureLoaded_.clear();  // read it again even if the path is the same
        SaveSettings(settings_);
        ApplyFinishing();
        ShowStatus(true);
    });
    effectsHint_ = new QLabel;
    effectsHint_->setObjectName("muted");
    effectsHint_->setWordWrap(true);
    left->addWidget(effectsHint_);
    layout->addLayout(left, 2);

    auto* shape = new QVBoxLayout;
    shape->setSpacing(6);
    mirror_ = new QCheckBox;
    flip_ = new QCheckBox;
    shape->addWidget(mirror_);
    shape->addWidget(flip_);
    rotateLabel_ = new QLabel;
    shape->addWidget(rotateLabel_);
    auto* turns = new QGridLayout;
    auto* turnGroup = new QButtonGroup(this);
    for (int i = 0; i < 4; ++i) {
        rotate_[i] = new QRadioButton(QString::number(i * 90) + QChar(0x00B0));
        rotate_[i]->setObjectName("segment");
        turnGroup->addButton(rotate_[i], i);
        turns->addWidget(rotate_[i], i / 2, i % 2);
    }
    shape->addLayout(turns);
    auto* colour = new QVBoxLayout;
    colour->setSpacing(6);
    // zoom, left-right, up-down beside the shape; brightness, contrast, warmth in the other column
    const int least[6] = {100, -100, -100, -100, -100, -100};
    const int most[6] = {300, 100, 100, 100, 100, 100};
    for (int i = 0; i < 6; ++i) {
        QVBoxLayout* column = i < 3 ? shape : colour;
        auto* top = new QHBoxLayout;
        sliderLabel_[i] = new QLabel;
        sliderValue_[i] = new QLabel;
        sliderValue_[i]->setObjectName("muted");
        top->addWidget(sliderLabel_[i]);
        top->addStretch(1);
        top->addWidget(sliderValue_[i]);
        slider_[i] = new QSlider(Qt::Horizontal);
        slider_[i]->setRange(least[i], most[i]);
        slider_[i]->setSingleStep(5);
        slider_[i]->setPageStep(25);
        slider_[i]->setFocusPolicy(Qt::TabFocus);
        sliderLabel_[i]->setBuddy(slider_[i]);
        column->addLayout(top);
        column->addWidget(slider_[i]);
    }
    lowLight_ = new QCheckBox;
    nameLabel_ = new QLabel;
    name_ = new QLineEdit;
    name_->setMaxLength(40);
    nameLabel_->setBuddy(name_);
    reset_ = new QPushButton;
    colour->addWidget(lowLight_);
    colour->addWidget(nameLabel_);
    colour->addWidget(name_);
    colour->addWidget(reset_);
    shape->addStretch(1);
    colour->addStretch(1);
    layout->addLayout(shape, 1);
    layout->addLayout(colour, 1);

    ShowEffects();
    auto changed = [this] {
        SaveSettings(settings_);
        ApplyFinishing();
    };
    connect(mirror_, &QCheckBox::toggled, this, [this, changed](bool on) {
        settings_.effects.mirror = on;
        changed();
    });
    connect(flip_, &QCheckBox::toggled, this, [this, changed](bool on) {
        settings_.effects.flip = on;
        changed();
    });
    connect(turnGroup, &QButtonGroup::idClicked, this, [this, changed](int id) {
        settings_.effects.rotate = id * 90;
        changed();
    });
    int* values[6] = {&settings_.effects.zoom,       &settings_.effects.panX,     &settings_.effects.panY,
                      &settings_.effects.brightness, &settings_.effects.contrast, &settings_.effects.warmth};
    for (int i = 0; i < 6; ++i) {
        int* value = values[i];
        connect(slider_[i], &QSlider::valueChanged, this, [this, i, value, changed](int now) {
            *value = now;
            sliderValue_[i]->setText(i == 0 ? QString::number(now) + "%" : QString::number(now));
            changed();
        });
    }
    connect(lowLight_, &QCheckBox::toggled, this, [this, changed](bool on) {
        settings_.effects.lowLight = on;
        changed();
    });
    connect(name_, &QLineEdit::textChanged, this, [this, changed](const QString& text) {
        settings_.videoLabel = text.trimmed().toStdWString();
        changed();
    });
    connect(reset_, &QPushButton::clicked, this, [this] {
        settings_.effects = Effects{};
        SaveSettings(settings_);
        ShowEffects();
        ApplyFinishing();
    });
    return card;
}

void MainWindow::ShowEffects() {
    const Effects& e = settings_.effects;
    const int values[6] = {e.zoom, e.panX, e.panY, e.brightness, e.contrast, e.warmth};
    const QSignalBlocker quiet[] = {QSignalBlocker(mirror_), QSignalBlocker(flip_), QSignalBlocker(lowLight_),
                                    QSignalBlocker(name_)};
    mirror_->setChecked(e.mirror);
    flip_->setChecked(e.flip);
    lowLight_->setChecked(e.lowLight);
    rotate_[(e.rotate / 90) % 4]->setChecked(true);
    name_->setText(QString::fromStdWString(settings_.videoLabel));
    for (int i = 0; i < 6; ++i) {
        const QSignalBlocker still(slider_[i]);
        slider_[i]->setValue(values[i]);
        sliderValue_[i]->setText(i == 0 ? QString::number(values[i]) + "%" : QString::number(values[i]));
    }
}

void MainWindow::ApplyFinishing() {
    Finishing finishing;
    finishing.effects = settings_.effects;
    // The name as coverage values, drawn once here; the engine scales it to each picture.
    const QString name = QString::fromStdWString(settings_.videoLabel);
    if (!name.isEmpty()) {
        QFont font("Segoe UI");
        font.setPixelSize(44);
        font.setBold(true);
        const int width = QFontMetrics(font).horizontalAdvance(name) + 32;
        QImage mask(width, 64, QImage::Format_Grayscale8);
        mask.fill(0);
        QPainter p(&mask);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setFont(font);
        p.setPen(Qt::white);
        p.drawText(mask.rect(), Qt::AlignCenter, name);
        p.end();
        finishing.labelWidth = mask.width();
        finishing.labelHeight = mask.height();
        for (int y = 0; y < mask.height(); ++y) {
            finishing.label.insert(finishing.label.end(), mask.constScanLine(y), mask.constScanLine(y) + mask.width());
        }
    }
    if (paused_) {  // the idle artwork with "Video paused" under it
        QImage cover(1280, 720, QImage::Format_RGB32);
        cover.fill(QColor(0x14, 0x18, 0x1e));
        QPainter p(&cover);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.drawImage(cover.rect(), QImage(":/art/idle.png"));
        QFont font("Segoe UI");
        font.setPixelSize(44);
        font.setBold(true);
        p.setFont(font);
        const QString words = Plain(text_->coverText);
        const int width = QFontMetrics(font).horizontalAdvance(words) + 80;
        const QRect pill((1280 - width) / 2, 590, width, 84);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x0b, 0x1f, 0x4b));
        p.drawRoundedRect(pill, 42, 42);
        p.setPen(Qt::white);
        p.drawText(pill, Qt::AlignCenter, words);
        p.end();
        finishing.coverWidth = cover.width();
        finishing.coverHeight = cover.height();
        finishing.cover.resize(static_cast<size_t>(cover.width()) * cover.height() * 2);
        BgraToYuy2(cover.constBits(), cover.width(), cover.height(), static_cast<int>(cover.bytesPerLine()),
                   finishing.cover.data());
    }
    if (settings_.background > 0 && Segmenter::Supported()) {
        auto toYuy2 = [](const QImage& image, std::vector<uint8_t>* out) {
            out->resize(static_cast<size_t>(image.width()) * image.height() * 2);
            BgraToYuy2(image.constBits(), image.width(), image.height(), static_cast<int>(image.bytesPerLine()), out->data());
        };
        if (settings_.background == 1) {
            finishing.backgroundMode = BackgroundMode::SlightBlur;
        } else if (settings_.background == 2) {
            finishing.backgroundMode = BackgroundMode::StrongBlur;
        } else if (settings_.background <= 6) {
            const QColor colours[4] = {QColor(0x0b, 0x1f, 0x4b), QColor(0x6b, 0x72, 0x80), QColor(0x00, 0xa0, 0x40), Qt::white};
            QImage plain(64, 36, QImage::Format_RGB32);
            plain.fill(colours[settings_.background - 3]);
            finishing.backgroundMode = BackgroundMode::Picture;
            toYuy2(plain, &finishing.background);
            finishing.backgroundWidth = plain.width();
            finishing.backgroundHeight = plain.height();
        } else {
            if (pictureLoaded_ != settings_.backgroundPicture) {  // read and fitted once, not on every change
                pictureLoaded_ = settings_.backgroundPicture;
                picturePixels_.clear();
                QImage image(QString::fromStdWString(pictureLoaded_));
                if (!image.isNull()) {
                    image = image.scaled(1280, 720, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                    image = image.copy((image.width() - 1280) / 2, (image.height() - 720) / 2, 1280, 720)
                                .convertToFormat(QImage::Format_RGB32);
                    toYuy2(image, &picturePixels_);
                }
            }
            // Without a readable picture the background is still hidden.
            finishing.backgroundMode = picturePixels_.empty() ? BackgroundMode::StrongBlur : BackgroundMode::Picture;
            finishing.background = picturePixels_;
            finishing.backgroundWidth = picturePixels_.empty() ? 0 : 1280;
            finishing.backgroundHeight = picturePixels_.empty() ? 0 : 720;
        }
    }
    finishing.insetCutout = settings_.insetCutout && Segmenter::Supported();
    feeder_.SetFinishing(finishing);
}

void MainWindow::SetPaused(bool paused) {
    if (!sending_) return;
    paused_ = paused;
    ApplyFinishing();
    SayPosition(std::wstring(), false);
    ShowStatus(true);
    UpdatePreview();
}

QWidget* MainWindow::BuildGuidePage() {
    auto* card = Card();
    auto* layout = new QHBoxLayout(card);
    layout->setSpacing(18);
    auto* steps = new QVBoxLayout;
    steps->setSpacing(12);
    for (int i = 0; i < 4; ++i) {
        auto* row = new QHBoxLayout;
        auto* number = new QLabel(QString::number(i + 1));
        number->setObjectName("number");
        number->setAlignment(Qt::AlignCenter);
        stepNumber_[i] = number;
        auto* texts = new QVBoxLayout;
        texts->setSpacing(2);
        stepTitle_[i] = Heading();
        stepText_[i] = Readable();
        texts->addWidget(stepTitle_[i]);
        texts->addWidget(stepText_[i]);
        row->addWidget(number, 0, Qt::AlignTop);
        row->addLayout(texts, 1);
        steps->addLayout(row);
    }
    steps->addStretch(1);
    auto* tips = new QVBoxLayout;
    tipsTitle_ = Heading();
    tipsTitle_->setWordWrap(true);
    tips_ = Readable();
    trouble_ = new QPushButton;
    tips->addWidget(tipsTitle_);
    tips->addWidget(tips_);
    tips->addStretch(1);
    tips->addWidget(trouble_);
    layout->addLayout(steps, 3);
    layout->addLayout(tips, 2);
    connect(trouble_, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl(QString(kRepository) + "/blob/main/docs/troubleshooting.md")); });
    return card;
}

QWidget* MainWindow::BuildSettingsPage() {
    auto* card = Card();
    auto* layout = new QVBoxLayout(card);
    layout->addWidget(general_ = Heading());
    auto* row = new QHBoxLayout;
    languageLabel_ = new QLabel;
    language_ = new QComboBox;
    language_->addItems({QString(), "English", "Bahasa Indonesia"});
    language_->setCurrentIndex(settings_.language == L"en" ? 1 : settings_.language == L"id" ? 2 : 0);
    languageLabel_->setBuddy(language_);
    themeLabel_ = new QLabel;
    row->addWidget(languageLabel_);
    row->addWidget(language_);
    row->addSpacing(24);
    row->addWidget(themeLabel_);
    auto* group = new QButtonGroup(this);
    for (int i = 0; i < 3; ++i) {
        themeButton_[i] = new QRadioButton;
        themeButton_[i]->setObjectName("segment");
        group->addButton(themeButton_[i], i);
        row->addWidget(themeButton_[i]);
    }
    themeButton_[settings_.theme == L"dark" ? 1 : settings_.theme == L"system" ? 2 : 0]->setChecked(true);
    row->addStretch(1);
    layout->addLayout(row);
    layout->addSpacing(12);
    background_ = Heading();
    autoStart_ = new QCheckBox;
    autoStart_->setChecked(settings_.startSendingOnOpen);
    runAtLogin_ = new QCheckBox;
    runAtLogin_->setChecked(IsRunAtLogin());
    closeNote_ = new QLabel;
    closeNote_->setObjectName("muted");
    closeNote_->setWordWrap(true);
    exit_ = new QPushButton;
    layout->addWidget(background_);
    layout->addWidget(autoStart_);
    layout->addWidget(runAtLogin_);
    layout->addWidget(closeNote_);
    layout->addSpacing(8);
    updates_ = Heading();
    checkUpdates_ = new QCheckBox;
    checkUpdates_->setChecked(settings_.checkUpdates);
    updateNote_ = new QLabel;
    updateNote_->setObjectName("muted");
    updateNote_->setWordWrap(true);
    checkNow_ = new QPushButton;
    updateResult_ = Readable();
    updateResult_->setVisible(false);
    auto* checkRow = new QHBoxLayout;
    checkRow->addWidget(checkUpdates_);
    checkRow->addSpacing(16);
    checkRow->addWidget(checkNow_);
    checkRow->addStretch(1);
    layout->addWidget(updates_);
    layout->addLayout(checkRow);
    layout->addWidget(updateNote_);
    layout->addWidget(updateResult_);
    connect(checkUpdates_, &QCheckBox::toggled, this, [this](bool on) {
        settings_.checkUpdates = on;
        SaveSettings(settings_);
    });
    connect(checkNow_, &QPushButton::clicked, this, [this] { CheckForUpdates(true); });
    layout->addStretch(1);
    layout->addWidget(exit_, 0, Qt::AlignLeft);

    connect(language_, &QComboBox::currentIndexChanged, this, [this](int index) {
        settings_.language = index == 1 ? L"en" : index == 2 ? L"id" : L"auto";
        SaveSettings(settings_);
        text_ = ChooseLanguage(settings_.language);
        Retranslate();
        if (!sending_) RefreshSources();  // screen and window labels are translated
    });
    connect(group, &QButtonGroup::idClicked, this, [this](int id) {
        settings_.theme = id == 1 ? L"dark" : id == 2 ? L"system" : L"light";
        SaveSettings(settings_);
        ApplyThemeChoice();
    });
    connect(autoStart_, &QCheckBox::toggled, this, [this](bool on) {
        settings_.startSendingOnOpen = on;
        SaveSettings(settings_);
    });
    connect(runAtLogin_, &QCheckBox::clicked, this, [this](bool on) {
        SetRunAtLogin(on);
        runAtLogin_->setChecked(IsRunAtLogin());
    });
    connect(exit_, &QPushButton::clicked, this, [this] { Quit(); });
    return card;
}

QWidget* MainWindow::BuildAboutPage() {
    auto* card = Card();
    auto* layout = new QVBoxLayout(card);
    aboutLabel_ = Heading();
    about_ = new QPlainTextEdit;
    about_->setReadOnly(true);
    about_->setTabChangesFocus(true);
    about_->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    aboutLabel_->setBuddy(about_);
    auto* links = new QHBoxLayout;
    for (int i = 0; i < 3; ++i) links->addWidget(link_[i] = new QPushButton, 1);
    layout->addWidget(aboutLabel_);
    layout->addWidget(about_, 1);
    layout->addLayout(links);
    const char* pages[3] = {"/releases", "/blob/main/PRIVACY.md", "/blob/main/THIRD_PARTY_NOTICES.md"};
    for (int i = 0; i < 3; ++i) {
        const QUrl url(QString(kRepository) + pages[i]);
        connect(link_[i], &QPushButton::clicked, this, [url] { QDesktopServices::openUrl(url); });
    }
    return card;
}

// ------------------------------------------------------------------------------------------ tray

void MainWindow::BuildTray() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    tray_ = new QSystemTrayIcon(qApp->windowIcon(), this);
    trayMenu_ = new QMenu(this);
    tray_->setContextMenu(trayMenu_);
    connect(trayMenu_, &QMenu::aboutToShow, this, [this] { FillTrayMenu(); });
    connect(tray_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) ShowAndRaise();
    });
    FillTrayMenu();
    tray_->show();
}

void MainWindow::FillTrayMenu() {
    // Screens and windows come and go: show what is there now. Not while the network dialog is open.
    if (!sending_ && !QApplication::activeModalWidget() && combo_->count() > 0) RefreshSources();
    trayMenu_->clear();
    QAction* open = trayMenu_->addAction(T(text_->trayOpen), this, [this] { ShowAndRaise(); });
    trayMenu_->setDefaultAction(open);
    trayMenu_->addAction(T(sending_ ? text_->stop : text_->start), this, [this] { sending_ ? StopSending() : StartSending(); });
    if (sending_) trayMenu_->addAction(T(paused_ ? text_->resume : text_->pause), this, [this] { SetPaused(!paused_); });
    // Choosing here follows the same rules as the list: a screen or window is not shared until Start is chosen.
    QMenu* sources = trayMenu_->addMenu(T(text_->traySource));
    for (int i = 0; i < combo_->count(); ++i) {
        QString label = combo_->itemText(i);
        if (label.size() > 60) label = label.left(60) + "...";
        QAction* action = sources->addAction(label.replace("&", "&&"), this, [this, i] {
            if (i < combo_->count()) combo_->setCurrentIndex(i);
        });
        action->setCheckable(true);
        action->setChecked(i == combo_->currentIndex());
    }
    trayMenu_->addAction(T(text_->traySettings), this, [this] {
        ShowAndRaise();
        tabs_->setCurrentIndex(kSettingsTab);
    });
    trayMenu_->addSeparator();
    trayMenu_->addAction(T(text_->trayExit), this, [this] { Quit(); });
}

// ------------------------------------------------------------------------------------------ looks and texts

void MainWindow::ApplyThemeChoice() {
    static bool applying = false;  // setting the colour scheme reports a change of colour scheme
    if (applying) return;
    applying = true;
    ApplyTheme(*qApp, QString::fromStdWString(settings_.theme));
    applying = false;
    SetIcons();
    update();
}

void MainWindow::SetIcons() {
    const bool contrast = HighContrast();
    const Theme& theme = CurrentTheme();
    const QColor ink = contrast ? palette().color(QPalette::ButtonText) : theme.text;
    const QColor accent = contrast ? ink : theme.accentText;
    const QColor white = contrast ? palette().color(QPalette::HighlightedText) : QColor(Qt::white);
    const char16_t glyphs[kTabs] = {kGlyphVideo, kGlyphMonitor, kGlyphEffects, kGlyphGuide, kGlyphSettings, kGlyphInfo};
    for (int i = 0; i < kTabs; ++i) tabs_->setTabIcon(i, Glyph(glyphs[i], ink, white));
    cameraIcon_->setPixmap(Glyph(kGlyphCamera, accent, accent).pixmap(44, 44));
    previewIcon_->setPixmap(Glyph(kGlyphMonitor, accent, accent).pixmap(20, 20));
    refresh_->setIcon(Glyph(kGlyphRefresh, ink, ink));
    network_->setIcon(Glyph(kGlyphSettings, network_->isEnabled() ? ink : theme.muted, ink));
    start_->setIcon(Glyph(sending_ ? kGlyphStop : kGlyphPlay, contrast ? ink : white, white));
    exit_->setIcon(Glyph(kGlyphPower, ink, ink));
    pause_->setIcon(Glyph(paused_ ? kGlyphPlay : kGlyphPause, ink, ink));
}

void MainWindow::Retranslate() {
    const Strings& t = *text_;
    header_->subtitle()->setText(T(t.subtitle));
    const wchar_t* tabs[kTabs] = {t.tabVideo, t.tabPresentation, t.tabEffects, t.tabGuide, t.tabSettings, t.tabAbout};
    for (int i = 0; i < kTabs; ++i) tabs_->setTabText(i, T(tabs[i]));
    tabs_->setAccessibleName("Tumon");
    sourceLabel_->setText(T(t.cameraLabel));
    combo_->setAccessibleName(Plain(t.cameraLabel));
    refresh_->setText(T(t.refresh));
    UpdateSettingsButton();
    previewLabel_->setText(T(t.previewLabel));
    showPreview_->setText(T(t.showPreview));
    positionCheck_->setText(T(t.positionCheck));
    positionKeep_->setText(T(t.positionKeep));
    BuildPhoneControls(phoneShown_);  // in the new language
    UpdatePhoneControls(phoneShown_);
    if (positionText_->isVisibleTo(this)) SayPosition(std::wstring(), false);  // it was in the other language
    insetPreviewLabel_->setText(T(t.previewLabel));
    insetEnable_->setText(T(t.insetEnable));
    insetCameraLabel_->setText(T(t.insetCameraLabel));
    insetCutout_->setText(T(t.insetCutout));
    insetCamera_->setAccessibleName(Plain(t.insetCameraLabel));
    insetCornerLabel_->setText(T(t.insetCornerLabel));
    for (int i = 0; i < 4; ++i) {
        corner_[i]->setText(T(t.corners[i]));
        corner_[i]->setAccessibleName(Plain(t.insetCornerLabel) + " " + Plain(t.corners[i]));
    }
    insetSizeLabel_->setText(T(t.insetSizeLabel));
    for (int i = 0; i < 3; ++i) {
        size_[i]->setText(T(t.sizes[i]));
        size_[i]->setAccessibleName(Plain(t.insetSizeLabel) + " " + Plain(t.sizes[i]));
    }
    UpdateInsetControls();
    for (int i = 0; i < 4; ++i) {
        wchar_t step[40];
        swprintf_s(step, t.stepLabel, i + 1);
        stepTitle_[i]->setText(T(step));
        stepText_[i]->setText(T(t.steps[i]));
        stepText_[i]->setAccessibleName(T(step) + ": " + T(t.steps[i]));
    }
    effectsPreviewLabel_->setText(T(t.previewLabel));
    effectsHint_->setText(T(t.effectsHint));
    mirror_->setText(T(t.mirror));
    mirror_->setAccessibleDescription(T(t.effectsHint));
    flip_->setText(T(t.flip));
    rotateLabel_->setText(T(t.rotateLabel));
    for (int i = 0; i < 4; ++i) rotate_[i]->setAccessibleName(Plain(t.rotateLabel) + " " + rotate_[i]->text());
    for (int i = 0; i < 6; ++i) {
        sliderLabel_[i]->setText(T(t.sliders[i]));
        slider_[i]->setAccessibleName(i == 0 ? T(t.sliders[i]) + " (%)" : T(t.sliders[i]));  // zoom has a unit
    }
    lowLight_->setText(T(t.lowLight));
    nameLabel_->setText(T(t.nameLabel));
    name_->setAccessibleName(Plain(t.nameLabel));
    reset_->setText(T(t.resetEffects));
    backgroundLabel_->setText(T(t.backgroundLabel));
    background_choice_->setAccessibleName(Plain(t.backgroundLabel));
    {
        const QSignalBlocker quiet(background_choice_);
        for (int i = 0; i < 8; ++i) background_choice_->setItemText(i, T(t.backgrounds[i]));
    }
    choosePicture_->setText(T(t.choosePicture));
    ApplyFinishing();  // the cover's words are translated
    tipsTitle_->setText(T(t.tipsLabel));
    tips_->setText(T(t.tips));
    tips_->setAccessibleName(T(t.tipsLabel) + " " + T(t.tips));
    trouble_->setText(T(t.troubleButton));
    general_->setText(T(t.groupGeneral));
    languageLabel_->setText(T(t.languageLabel));
    language_->setItemText(0, T(t.languageAuto));
    themeLabel_->setText(T(t.themeLabel));
    const wchar_t* themes[3] = {t.themeLight, t.themeDark, t.themeSystem};
    for (int i = 0; i < 3; ++i) {
        themeButton_[i]->setText(T(themes[i]));
        themeButton_[i]->setAccessibleName(Plain(t.themeLabel) + " " + Plain(themes[i]));
    }
    background_->setText(T(t.groupBackground));
    autoStart_->setText(T(t.autoStart));
    runAtLogin_->setText(T(t.runAtLogin));
    closeNote_->setText(T(t.closeNote));
    exit_->setText(T(t.exitButton));
    updates_->setText(T(t.groupUpdates));
    checkUpdates_->setText(T(t.checkUpdates));
    updateNote_->setText(T(t.checkUpdatesNote));
    checkUpdates_->setAccessibleDescription(T(t.checkUpdatesNote));
    checkNow_->setText(T(t.checkNow));
    updateResult_->setVisible(false);  // it was in the other language

    wchar_t version[600];
    swprintf_s(version, t.aboutText, TUMON_VERSION_STRING);
    QString about = T(version);
    if (RtspSource::Supported()) about += "\n" + T(t.aboutFfmpeg);
    about += "\n" + QString("Qt %1 (LGPL v3).").arg(qVersion());
    about += "\n\n" + T(t.aboutKeys);
    aboutLabel_->setText(T(t.aboutLabel));
    about_->setPlainText(about);
    about_->setAccessibleName(Plain(t.aboutLabel));
    const wchar_t* links[3] = {t.releasesButton, t.privacyButton, t.noticesButton};
    for (int i = 0; i < 3; ++i) link_[i]->setText(T(links[i]));
    ShowStatus(false);
    UpdatePreview();
}

// ------------------------------------------------------------------------------------------ updates

void MainWindow::AutoCheckUpdates() {
    if (settings_.checkUpdates) CheckForUpdates(false);
}

void MainWindow::CheckForUpdates(bool asked) {
    if (updateBusy_) return;
    if (updateThread_.joinable()) updateThread_.join();
    updateBusy_ = true;
    if (asked) {
        updateResult_->setText(T(text_->updateChecking));
        updateResult_->setAccessibleName(updateResult_->text());
        updateResult_->setVisible(true);
    }
    updateThread_ = std::thread([this, asked] {
        Version latest{};
        const bool ok = FetchLatestVersion(&latest);
        // The destructor waits for this thread, so the window is still there; the queued call is dropped if it goes.
        QMetaObject::invokeMethod(this, [this, asked, ok, latest] { UpdateChecked(asked, ok, latest); },
                                  Qt::QueuedConnection);
    });
}

void MainWindow::UpdateChecked(bool asked, bool ok, const Version& latest) {
    updateBusy_ = false;
    const Version current = ThisVersion();
    const bool newer = ok && IsNewer(latest, current);
    if (asked) {
        // Said where the button is. A newer version also opens the notice, even one skipped before.
        const QString result = !ok     ? T(text_->updateFailed)
                               : newer ? T(text_->updateText).arg(QString::fromStdString(ToString(latest)),
                                                                  QString::fromStdString(ToString(current)))
                                       : T(text_->updateNone).arg(QString::fromStdString(ToString(current)));
        updateResult_->setText(result);
        updateResult_->setAccessibleName(result);
        updateResult_->setVisible(true);
        QAccessibleAnnouncementEvent event(this, result);
        QAccessible::updateAccessibility(&event);
    }
    if (!newer) return;
    if (!asked && QString::fromStdString(ToString(latest)).toStdWString() == settings_.skippedVersion) return;
    newVersion_ = latest;
    updatePending_ = true;
    if (isVisible() && !isMinimized()) {
        ShowUpdateNotice();
    } else if (tray_) {  // started hidden: say it in the notification area, and ask when the window is opened
        tray_->showMessage(Plain(text_->updateTitle),
                           Plain(text_->updateText).arg(QString::fromStdString(ToString(latest)),
                                                        QString::fromStdString(ToString(current))),
                           QSystemTrayIcon::Information);
    }
}

void MainWindow::ShowUpdateNotice() {
    if (!updatePending_ || QApplication::activeModalWidget()) return;
    updatePending_ = false;
    const QString latest = QString::fromStdString(ToString(newVersion_));
    auto* box = new QMessageBox(QMessageBox::Information, Plain(text_->updateTitle),
                                T(text_->updateText).arg(latest, QString::fromStdString(ToString(ThisVersion()))),
                                QMessageBox::NoButton, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton* download = box->addButton(T(text_->updateDownload), QMessageBox::AcceptRole);
    QPushButton* skip = box->addButton(T(text_->updateSkip), QMessageBox::DestructiveRole);
    QPushButton* later = box->addButton(T(text_->updateLater), QMessageBox::RejectRole);
    box->setDefaultButton(download);
    box->setEscapeButton(later);
    const std::wstring page = ReleasePage(newVersion_);
    connect(box, &QMessageBox::finished, this, [this, box, download, skip, latest, page] {
        if (box->clickedButton() == download) {
            QDesktopServices::openUrl(QUrl(QString::fromStdWString(page)));
        } else if (box->clickedButton() == skip) {
            settings_.skippedVersion = latest.toStdWString();
            SaveSettings(settings_);
        }
    });
    box->open();  // does not stop sending or the rest of the program
}

// ------------------------------------------------------------------------------------------ sources

const MainWindow::Source* MainWindow::SelectedSource() const {
    const int index = combo_->currentIndex();
    if (index < 0 || static_cast<size_t>(index) >= sources_.size()) return nullptr;
    return &sources_[index];
}

void MainWindow::RememberSource(const Source& source) {
    if (source.kind == SourceKind::Window) return;  // windows are not remembered: titles can hold private things
    settings_.useNetwork = source.kind == SourceKind::Network;
    settings_.usePhone = source.kind == SourceKind::Phone;
    if (source.kind == SourceKind::Camera) {
        settings_.camera = source.label;
        settings_.screen.clear();
    } else if (source.kind == SourceKind::Screen) {
        settings_.screen = source.device;
    } else if (source.kind == SourceKind::Network && source.profile >= 0) {
        settings_.networkProfile = source.profile;
    }
    SaveSettings(settings_);
}

// Cameras first, then the network camera, screens, and the windows that are open now.
void MainWindow::RefreshSources() {
    installed_ = IsTumonCameraInstalled();
    const Strings& t = *text_;
    const Source* current = SelectedSource();
    const HWND keepWindow = current ? current->window : nullptr;

    std::vector<Source> sources;
    int selected = -1;
    const bool decoded = settings_.useNetwork || settings_.usePhone;  // a network camera or the phone is chosen
    for (const std::wstring& name : ListSourceCameras()) {
        if (!decoded && settings_.screen.empty() && name == settings_.camera) selected = static_cast<int>(sources.size());
        sources.push_back({SourceKind::Camera, name, L"", nullptr, nullptr});
    }
    // Keep showing a saved camera that is unplugged right now: the engine waits for it.
    if (selected < 0 && !decoded && settings_.screen.empty() && !settings_.camera.empty()) {
        selected = static_cast<int>(sources.size());
        sources.push_back({SourceKind::Camera, settings_.camera, L"", nullptr, nullptr});
    }
    if (RtspSource::Supported()) {
        // Each saved network camera is an entry of its own, so switching cameras is one choice in the list.
        if (settings_.networkProfiles.empty()) {
            if (settings_.useNetwork) selected = static_cast<int>(sources.size());
            sources.push_back({SourceKind::Network, t.sourceNetwork, L"", nullptr, nullptr});
        }
        for (int i = 0; i < static_cast<int>(settings_.networkProfiles.size()); ++i) {
            wchar_t label[300];
            _snwprintf_s(label, _TRUNCATE, t.sourceNetworkNamed, settings_.networkProfiles[i].name.c_str());
            if (settings_.useNetwork && i == settings_.networkProfile) selected = static_cast<int>(sources.size());
            sources.push_back({SourceKind::Network, label, L"", nullptr, nullptr, i});
        }
    }
    if (PhoneSource::Supported()) {
        if (settings_.usePhone) selected = static_cast<int>(sources.size());
        sources.push_back({SourceKind::Phone, t.sourcePhone, L"", nullptr, nullptr});
    }
    int number = 0;
    for (const ScreenInfo& screen : ListScreens()) {
        wchar_t label[100];
        swprintf_s(label, screen.primary ? t.sourceMainScreen : t.sourceScreen, ++number, screen.width, screen.height);
        if (!decoded && screen.device == settings_.screen) selected = static_cast<int>(sources.size());
        sources.push_back({SourceKind::Screen, label, screen.device, screen.monitor, nullptr});
    }
    for (const WindowInfo& window : ListWindows()) {
        wchar_t label[300];
        _snwprintf_s(label, _TRUNCATE, t.sourceWindow, window.title.c_str());
        if (window.window == keepWindow) selected = static_cast<int>(sources.size());
        sources.push_back({SourceKind::Window, label, L"", nullptr, window.window});
    }
    if (selected < 0 && !sources.empty()) selected = 0;

    {
        const QSignalBlocker quiet(combo_);  // filling the list is not the user choosing
        combo_->clear();
        for (const Source& source : sources) combo_->addItem(QString::fromStdWString(source.label));
        combo_->setCurrentIndex(selected);
    }
    sources_ = std::move(sources);
    RefreshInsetCameras();
    UpdateInsetControls();
    network_->setVisible(RtspSource::Supported() || PhoneSource::Supported());
    UpdateSettingsButton();
    SetIcons();
    ShowStatus(false);
}

// The user chose another source, in the window or in the tray menu.
void MainWindow::SourceChosen() {
    UpdateSettingsButton();
    UpdateInsetControls();
    SetIcons();
    if (!SelectedSource()) return;
    const Source source = *SelectedSource();
    RememberSource(source);
    if (!sending_) return;
    // Camera to camera switches at once. Anything involving a screen or window stops first: arrowing through the list
    // must never share things one after another. A network camera needs Start too: arrowing past it must not open a
    // connection.
    if (source.kind == SourceKind::Camera && sendingKind_ == SourceKind::Camera) {
        StartSending();
    } else {
        StopSending(false);
        SayStatus(text_->statusSourceChanged, true);
    }
}

// The settings button belongs to the network camera or the phone, whichever is chosen; its text says which.
void MainWindow::UpdateSettingsButton() {
    const Source* source = SelectedSource();
    const bool phone = source && source->kind == SourceKind::Phone;
    network_->setText(T(phone ? text_->phoneButton : text_->networkButton));
    network_->setEnabled(source && (source->kind == SourceKind::Network || phone));
}

bool MainWindow::EditPhoneCamera() {
    const Strings& t = *text_;
    QDialog dialog(this);
    dialog.setWindowTitle(Plain(t.phoneTitle));
    dialog.setMinimumWidth(440);
    auto* layout = new QVBoxLayout(&dialog);
    auto field = [&](const wchar_t* label, const std::wstring& value, bool secret) {
        auto* name = new QLabel(T(label));
        name->setWordWrap(true);
        auto* edit = new QLineEdit(QString::fromStdWString(value));
        if (secret) edit->setEchoMode(QLineEdit::Password);
        name->setBuddy(edit);
        edit->setAccessibleName(Plain(label));
        layout->addWidget(name);
        layout->addWidget(edit);
        return edit;
    };
    QLineEdit* address = field(t.phoneAddress, settings_.phoneAddress, false);
    // Phones that announce themselves on the network: choosing one fills in the address.
    auto* find = new QPushButton(T(t.phoneFind));
    find->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    // Over a USB cable: adb forwards the phone's port to this PC (needs USB debugging on the phone).
    auto* usb = new QPushButton(T(t.phoneUsb));
    usb->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    auto* ways = new QHBoxLayout;
    ways->addWidget(find);
    ways->addWidget(usb);
    ways->addStretch(1);
    layout->addLayout(ways);
    auto* foundLabel = new QLabel(T(t.phoneFoundLabel));
    auto* found = new QListWidget;
    found->setAccessibleName(Plain(t.phoneFoundLabel));
    found->setMaximumHeight(110);
    foundLabel->setBuddy(found);
    foundLabel->setVisible(false);
    found->setVisible(false);
    layout->addWidget(foundLabel);
    layout->addWidget(found);
    auto* searchNote = Readable();
    searchNote->setVisible(false);
    layout->addWidget(searchNote);
    auto say = [this, searchNote](const wchar_t* text) {
        searchNote->setText(T(text));
        searchNote->setAccessibleName(searchNote->text());
        searchNote->setVisible(true);
        QAccessibleAnnouncementEvent event(this, searchNote->text());
        QAccessible::updateAccessibility(&event);
    };
    QPointer<QDialog> alive(&dialog);
    connect(find, &QPushButton::clicked, &dialog, [=, &t] {
        find->setEnabled(false);
        say(t.phoneSearching);
        std::thread([=, &t] {
            std::vector<FoundPhone> phones = FindPhones(3000);
            QMetaObject::invokeMethod(qApp, [=, &t] {
                if (!alive) return;  // the dialog was closed meanwhile
                find->setEnabled(true);
                found->clear();
                for (const FoundPhone& phone : phones) {
                    auto* item = new QListWidgetItem(QString::fromStdString(phone.name + "  (" + phone.address + ")"));
                    item->setData(Qt::UserRole, QString::fromStdString(phone.address));
                    found->addItem(item);
                }
                foundLabel->setVisible(!phones.empty());
                found->setVisible(!phones.empty());
                if (phones.empty()) {
                    say(t.phoneNoneFound);
                    return;
                }
                wchar_t text[200];
                swprintf_s(text, t.phoneFoundCount, static_cast<int>(phones.size()));
                say(text);
                found->setCurrentRow(0);
                found->setFocus();
            }, Qt::QueuedConnection);
        }).detach();
    });
    connect(usb, &QPushButton::clicked, &dialog, [=, &t] {
        usb->setEnabled(false);
        say(t.phoneUsbWorking);
        std::thread([=, &t] {
            const UsbForward forward = ForwardPhoneOverUsb();
            QMetaObject::invokeMethod(qApp, [=, &t] {
                if (!alive) return;
                usb->setEnabled(true);
                if (!forward.adbFound) return say(t.phoneUsbNoAdb);
                switch (forward.outcome) {
                    case AdbOutcome::Ok:
                        address->setText(QString::fromStdString(forward.address));
                        return say(t.phoneUsbOk);
                    case AdbOutcome::NoPhone: return say(t.phoneUsbNoPhone);
                    case AdbOutcome::NotAllowed: return say(t.phoneUsbNotAllowed);
                    case AdbOutcome::ManyPhones: return say(t.phoneUsbMany);
                    case AdbOutcome::Failed: return say(t.phoneUsbFailed);
                }
            }, Qt::QueuedConnection);
        }).detach();
    });
    connect(found, &QListWidget::currentItemChanged, &dialog, [address](QListWidgetItem* item) {
        if (item) address->setText(item->data(Qt::UserRole).toString());
    });
    QLineEdit* code = field(t.phoneCode, settings_.phoneCode, false);  // shown: it is read off the phone, not secret
    code->setMaxLength(static_cast<int>(kPhoneCodeLength));
    code->setInputMethodHints(Qt::ImhDigitsOnly);
    auto* note = Readable();
    note->setText(T(t.phoneNote));
    layout->addWidget(note);
    // Pairing: the phone's certificate is remembered at the first connection (ADR 0008).
    bool forget = false;
    if (!settings_.phonePin.empty()) {
        auto* paired = Readable();
        paired->setText(T(t.phonePaired));
        layout->addWidget(paired);
        auto* forgetButton = new QPushButton(T(t.phoneForget));
        forgetButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        layout->addWidget(forgetButton);
        connect(forgetButton, &QPushButton::clicked, &dialog, [&forget, forgetButton, paired] {
            forget = true;  // takes effect with OK
            forgetButton->setEnabled(false);
            paired->setVisible(false);
        });
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText(T(t.cancel));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const std::string entered = Utf8(address->text().trimmed().toStdWString());
        std::string host;
        uint16_t port = 0;
        if (!entered.empty() && !ParsePhoneAddress(entered, &host, &port)) {
            QMessageBox::warning(&dialog, Plain(t.phoneTitle), T(t.phoneBadAddress));
            address->setFocus();
            return;
        }
        if (!entered.empty() && !IsPhoneCode(Utf8(code->text().trimmed().toStdWString()))) {
            QMessageBox::warning(&dialog, Plain(t.phoneTitle), T(t.phoneBadCode));
            code->setFocus();
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return false;
    settings_.phoneAddress = address->text().trimmed().toStdWString();
    settings_.phoneCode = code->text().trimmed().toStdWString();
    if (forget) settings_.phonePin.clear();
    SaveSettings(settings_);
    return true;
}

bool MainWindow::EditNetworkCamera() {
    const Strings& t = *text_;
    QDialog dialog(this);
    dialog.setWindowTitle(Plain(t.networkTitle));
    dialog.setMinimumWidth(440);
    auto* layout = new QVBoxLayout(&dialog);

    // Everything is changed on a copy of the saved cameras: OK keeps it, Cancel forgets it.
    std::vector<NetworkProfile> profiles = settings_.networkProfiles;
    int current = ClampChosen(settings_.networkProfile, profiles.size());

    auto* savedLabel = new QLabel(T(t.networkProfileLabel));
    auto* saved = new QComboBox;
    saved->setAccessibleName(Plain(t.networkProfileLabel));
    savedLabel->setBuddy(saved);
    layout->addWidget(savedLabel);
    layout->addWidget(saved);
    auto* row = new QHBoxLayout;
    auto* saveNew = new QPushButton(T(t.networkSaveNew));
    auto* deleteButton = new QPushButton(T(t.networkDelete));
    for (QPushButton* button : {saveNew, deleteButton}) button->setAutoDefault(false);  // Enter is OK
    row->addWidget(saveNew);
    row->addWidget(deleteButton);
    row->addStretch(1);
    layout->addLayout(row);

    auto field = [&](const wchar_t* label, bool secret) {
        auto* name = new QLabel(T(label));
        auto* edit = new QLineEdit;
        if (secret) edit->setEchoMode(QLineEdit::Password);
        name->setBuddy(edit);
        edit->setAccessibleName(Plain(label));
        layout->addWidget(name);
        layout->addWidget(edit);
        return edit;
    };
    QLineEdit* address = field(t.networkAddress, false);
    QLineEdit* user = field(t.networkUser, false);
    QLineEdit* password = field(t.networkPassword, true);
    auto* note = Readable();
    note->setText(T(t.networkProfilesNote) + "\n" + T(t.networkNote));
    layout->addWidget(note);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Cancel)->setText(T(t.cancel));
    layout->addWidget(buttons);

    auto fillBoxes = [&] {  // the chosen saved camera into the boxes
        const NetworkProfile empty;
        const NetworkProfile& p = current >= 0 ? profiles[current] : empty;
        address->setText(QString::fromStdWString(p.address));
        user->setText(QString::fromStdWString(p.user));
        password->setText(QString::fromStdWString(p.password));
    };
    auto keep = [&] {  // the boxes into the chosen saved camera
        if (current < 0) return;
        profiles[current].address = address->text().trimmed().toStdWString();
        profiles[current].user = user->text().toStdWString();
        profiles[current].password = password->text().toStdWString();
    };
    auto list = [&] {
        const QSignalBlocker quiet(saved);
        saved->clear();
        for (const NetworkProfile& p : profiles) saved->addItem(QString::fromStdWString(p.name));
        if (profiles.empty()) saved->addItem(T(t.networkProfileNone));
        saved->setCurrentIndex(current < 0 ? 0 : current);
        saved->setEnabled(!profiles.empty());
        deleteButton->setEnabled(current >= 0);
        saveNew->setEnabled(static_cast<int>(profiles.size()) < kMaxNetworkProfiles);
    };
    // A usable address in the box, or a warning and the focus on the box.
    auto addressOk = [&](bool emptyOk) {
        const std::wstring entered = address->text().trimmed().toStdWString();
        std::string url;
        if ((entered.empty() && emptyOk) || (!entered.empty() && ComposeRtspUrl(Utf8(entered), "", "", &url))) return true;
        QMessageBox::warning(&dialog, Plain(t.networkTitle), T(t.networkBadAddress));
        address->setFocus();
        return false;
    };
    auto defaultName = [&] {
        const std::wstring host = HostOfAddress(address->text().trimmed().toStdWString());
        wchar_t numbered[60];
        swprintf_s(numbered, t.networkDefaultName, static_cast<int>(profiles.size()) + 1);
        return UniqueProfileName(profiles, host, numbered);
    };
    list();
    fillBoxes();

    connect(saved, &QComboBox::currentIndexChanged, &dialog, [&](int index) {
        if (profiles.empty() || index < 0) return;
        keep();
        current = index;
        fillBoxes();
        deleteButton->setEnabled(true);
    });
    connect(saveNew, &QPushButton::clicked, &dialog, [&] {
        if (!addressOk(false)) return;
        bool ok = false;
        const QString name = QInputDialog::getText(&dialog, Plain(t.networkNameTitle), T(t.networkNameLabel),
                                                   QLineEdit::Normal, QString::fromStdWString(defaultName()), &ok);
        if (!ok) return;
        // The boxes become the new camera; the one chosen before keeps what it had.
        profiles.push_back({UniqueProfileName(profiles, name.toStdWString(), defaultName()),
                            address->text().trimmed().toStdWString(), user->text().toStdWString(),
                            password->text().toStdWString()});
        current = static_cast<int>(profiles.size()) - 1;
        list();
        saved->setFocus();
    });
    connect(deleteButton, &QPushButton::clicked, &dialog, [&] {
        if (current < 0) return;
        wchar_t question[400];
        _snwprintf_s(question, _TRUNCATE, t.networkDeleteAsk, profiles[current].name.c_str());
        if (QMessageBox::question(&dialog, Plain(t.networkTitle), QString::fromWCharArray(question)) != QMessageBox::Yes) return;
        current = RemoveProfile(&profiles, current);
        list();
        fillBoxes();
        (profiles.empty() ? static_cast<QWidget*>(address) : saved)->setFocus();
    });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!addressOk(current < 0)) return;  // a saved camera needs an address; with none, empty boxes are fine
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return false;
    if (current >= 0) {
        keep();
    } else if (!address->text().trimmed().isEmpty()) {
        // The first camera is saved without asking for a name: its host (or "Camera 1") names it.
        profiles.push_back({defaultName(), address->text().trimmed().toStdWString(), user->text().toStdWString(),
                            password->text().toStdWString()});
        current = 0;
    }
    settings_.networkProfiles = std::move(profiles);
    settings_.networkProfile = current;
    SaveSettings(settings_);
    return true;
}

// ------------------------------------------------------------------------------------------ sending

void MainWindow::AutoStart() {
    const Source* source = SelectedSource();
    // Only a camera starts by itself. A screen or window is shared only when the user presses Start.
    if (settings_.startSendingOnOpen && installed_ && source &&
        (source->kind == SourceKind::Camera || (source->kind == SourceKind::Network && ChosenNetworkProfile(settings_)) ||
         (source->kind == SourceKind::Phone && !settings_.phoneAddress.empty()))) {
        StartSending();
    }
}

void MainWindow::StartSending() {
    const Source* selected = SelectedSource();
    if (!selected || !installed_) {
        ShowStatus(true);
        return;
    }
    const Source source = *selected;  // the dialog below runs an event loop, which may rebuild the list
    RememberSource(source);

    FeederOptions options;
    if (source.kind == SourceKind::Phone) {
        if (settings_.phoneAddress.empty() && (!EditPhoneCamera() || settings_.phoneAddress.empty())) return;
        options.url = Utf8(settings_.phoneAddress);
        options.phoneCode = Utf8(settings_.phoneCode);
        options.phonePin = Utf8(settings_.phonePin);
    }
    if (source.kind == SourceKind::Network) {
        if (!ChosenNetworkProfile(settings_)) {
            const bool saved = EditNetworkCamera();
            if (saved) QTimer::singleShot(0, this, [this] { RefreshSources(); });  // the new names, once Start is done
            if (!saved || !ChosenNetworkProfile(settings_)) return;
        }
        const NetworkProfile& camera = *ChosenNetworkProfile(settings_);
        if (!ComposeRtspUrl(Utf8(camera.address), Utf8(camera.user), Utf8(camera.password), &options.url)) {
            ShowStatus(true);
            return;
        }
    }
    feeder_.Stop();
    ApplyFinishing();  // stays paused over a restart (another source): nothing live is shown by surprise
    const unsigned session = ++session_;
    options.kind = source.kind;
    options.camera = source.label;
    options.monitor = source.monitor;
    options.window = source.window;
    sendingKind_ = source.kind;
    sendingInset_ = settings_.presentation && source.kind != SourceKind::Camera && insetCamera_->currentIndex() >= 0;
    if (sendingInset_) options.insetCamera = insetCamera_->currentText().toStdWString();
    options.insetCorner = static_cast<Corner>(settings_.insetCorner);
    options.insetSize = static_cast<InsetSize>(settings_.insetSize);
    // While a whole screen is shared, leave Tumon's own window out of the picture (it would show itself endlessly).
    SetWindowDisplayAffinity(reinterpret_cast<HWND>(winId()),
                             source.kind == SourceKind::Screen ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
    sending_ = true;
    lastStatus_ = FeederStatus{};
    lastStatus_.state = FeederState::Waiting;
    shownState_ = FeederState::Stopped;
    UpdatePhoneControls({});

    options.onPicture = [this, session](const uint8_t* yuy2, int width, int height, int stride) {
        if (session == session_) OnPicture(yuy2, width, height, stride);
    };
    options.onFraming = [this, session](const FramingReport& report) {
        QMetaObject::invokeMethod(this, [this, session, report] {
            if (session == session_) OnFraming(report);
        }, Qt::QueuedConnection);
    };
    quietUntil_ = 0;
    SayPosition(std::wstring(), false);
    UpdatePositionHints();
    feeder_.Start(options, [this, session](const FeederStatus& status) {
        QMetaObject::invokeMethod(this, [this, session, status] {
            if (session == session_) OnStatus(status);
        }, Qt::QueuedConnection);
    });
    SetIcons();
    UpdateInsetControls();
    ShowStatus(true);
    UpdatePreview();
}

// announce is false when the caller says why it stopped.
void MainWindow::StopSending(bool announce) {
    ++session_;
    feeder_.Stop();
    SetWindowDisplayAffinity(reinterpret_cast<HWND>(winId()), WDA_NONE);
    sending_ = false;
    sendingInset_ = false;
    paused_ = false;
    ApplyFinishing();
    lastStatus_ = FeederStatus{};
    shownState_ = FeederState::Stopped;
    quietUntil_ = 0;
    UpdatePhoneControls({});
    SayPosition(std::wstring(), false);
    SetIcons();
    UpdateInsetControls();
    ShowStatus(announce);
    UpdatePreview();
}

void MainWindow::OnStatus(const FeederStatus& status) {
    if (!sending_) return;
    // Announce when the state changes, and when the first app starts or the last one stops using the camera.
    const bool changed = status.state != shownState_ || status.minimized != lastStatus_.minimized ||
                         status.insetProblem != lastStatus_.insetProblem ||
                         status.backgroundProblem != lastStatus_.backgroundProblem ||
                         (status.consumers > 0) != (lastStatus_.consumers > 0);
    lastStatus_ = status;
    shownState_ = status.state;
    if (status.phoneControls != phoneShown_) UpdatePhoneControls(status.phoneControls);
    // The first time the phone accepts the code, remember its certificate: from then on only that phone is used.
    if (sendingKind_ == SourceKind::Phone && settings_.phonePin.empty() && !status.phoneFingerprint.empty()) {
        settings_.phonePin = QString::fromStdString(status.phoneFingerprint).toStdWString();
        SaveSettings(settings_);
    }
    if (status.state == FeederState::AlreadyRunning) {
        feeder_.Stop();
        const std::wstring message = DescribeStatus();
        sending_ = false;
        paused_ = false;
        SetIcons();
        SayStatus(message, true);
        UpdatePreview();
        return;
    }
    // A closed window ends the sharing: the user chooses again and presses Start.
    if (status.state == FeederState::CameraMissing && sendingKind_ == SourceKind::Window) {
        StopSending(false);
        SayStatus(text_->statusWindowGone, true);
        return;
    }
    // The camera going on and off for a position check would talk over the answer.
    const bool onOrOff = status.state == FeederState::Streaming || status.state == FeederState::Waiting;
    if (!onOrOff) quietUntil_ = 0;
    const bool quiet = onOrOff && status.consumers <= 0 && GetTickCount64() < quietUntil_;
    ShowStatus(changed && !quiet);  // announce changes of state, not the picture count every two seconds
    if (changed) UpdatePreview();
}

// Engine thread: shrink the picture to the preview's size; skip it while the last one is still on its way.
void MainWindow::OnPicture(const uint8_t* yuy2, int width, int height, int stride) {
    int wantWidth = 0, wantHeight = 0;
    {
        std::lock_guard<std::mutex> hold(pictureLock_);
        if (picturePending_ || pictureWidth_ <= 0 || pictureHeight_ <= 0) return;
        picturePending_ = true;
        wantWidth = pictureWidth_;
        wantHeight = pictureHeight_;
    }
    QImage image(wantWidth, wantHeight, QImage::Format_RGB32);
    const bool ok = !image.isNull() && FitYuy2ToBgra(yuy2, width, height, stride, image.bits(), wantWidth, wantHeight);
    const unsigned session = session_.load();
    QMetaObject::invokeMethod(this, [this, image, ok, session] {
        {
            std::lock_guard<std::mutex> hold(pictureLock_);
            picturePending_ = false;
        }
        if (ok && session == session_ && PreviewWanted()) VisiblePreview()->SetPicture(image);
    }, Qt::QueuedConnection);
}

// ------------------------------------------------------------------------------------------ position hints

void MainWindow::UpdatePositionHints() {
    feeder_.SetFramingHints(settings_.positionHints && FaceFinder::Supported() &&
                            IsCameraPicture(sendingKind_));
}

void MainWindow::SayPosition(const std::wstring& message, bool announce) {
    positionText_->setText(T(message));
    positionText_->setAccessibleName(positionText_->text());
    positionText_->setVisible(!message.empty());
    if (announce && !message.empty()) {
        QAccessibleAnnouncementEvent event(this, positionText_->text());
        QAccessible::updateAccessibility(&event);
    }
}

// Never turns the camera on without Start.
void MainWindow::CheckPosition() {
    const Strings& t = *text_;
    if (!sending_) return SayPosition(t.positionNeedStart, true);
    if (!IsCameraPicture(sendingKind_)) {
        return SayPosition(t.positionCameraOnly, true);
    }
    if (paused_) return SayPosition(t.positionPaused, true);
    quietUntil_ = GetTickCount64() + 15000;  // shortened when the answer comes
    SayPosition(t.positionChecking, false);
    feeder_.CheckFraming();
}

void MainWindow::OnFraming(const FramingReport& report) {
    if (!sending_ || paused_) return;
    if (report.asked) quietUntil_ = GetTickCount64() + 2000;
    std::wstring message = text_->positionHints[static_cast<int>(report.framing.hint)];
    if (report.framing.faces > 1) {
        wchar_t more[200];
        swprintf_s(more, text_->positionFaces, report.framing.faces);
        message += more;
    }
    SayPosition(message, true);
}

// ------------------------------------------------------------------------------------------ preview and status

// The preview is looked at only when its tab is the open one and the window can be seen.
bool MainWindow::PreviewWanted() const {
    const int tab = tabs_->currentIndex();
    return sending_ && settings_.showPreview && (tab == kVideoTab || tab == kPresentationTab || tab == kEffectsTab) && isVisible() && !isMinimized();
}

Preview* MainWindow::VisiblePreview() const {
    const int tab = tabs_->currentIndex();
    return tab == kPresentationTab ? insetPreview_ : tab == kEffectsTab ? effectsPreview_ : preview_;
}

std::wstring MainWindow::PreviewCaption() const {
    const Strings& t = *text_;
    if (!settings_.showPreview) return t.previewOff;
    if (!sending_) return t.previewStopped;
    if (lastStatus_.state == FeederState::Covered) return t.coverText;
    if (lastStatus_.state != FeederState::Streaming) return t.previewWaiting;
    wchar_t buffer[600];
    swprintf_s(buffer, t.previewShowing, lastStatus_.camera.c_str());
    return buffer;
}

// Decides whether the camera is wanted for the preview and refreshes the preview area.
void MainWindow::UpdatePreview() {
    const bool wanted = PreviewWanted();
    {
        const Preview* shown = VisiblePreview();
        const qreal ratio = shown->devicePixelRatioF();
        std::lock_guard<std::mutex> hold(pictureLock_);
        pictureWidth_ = wanted ? qRound(shown->width() * ratio) : 0;
        pictureHeight_ = wanted ? qRound(shown->height() * ratio) : 0;
    }
    feeder_.SetPreview(wanted);
    // Never leave an old picture up once the camera is closed.
    const bool pictures = lastStatus_.state == (paused_ ? FeederState::Covered : FeederState::Streaming);
    for (Preview* preview : {preview_, insetPreview_, effectsPreview_}) {
        if (!wanted || !pictures || preview != VisiblePreview()) preview->SetPicture(QImage());
        preview->SetCaption(T(PreviewCaption()));
    }
}

std::wstring MainWindow::DescribeStatus() const {
    const Strings& t = *text_;
    if (!installed_) return t.statusNotInstalled;
    const FeederStatus& s = lastStatus_;
    // Paused is said whether or not an app is watching.
    if (sending_ && paused_ && (s.state == FeederState::Covered || s.state == FeederState::Waiting ||
                                s.state == FeederState::Streaming)) {
        return t.statusPaused;
    }
    wchar_t buffer[600];
    const bool camera = sendingKind_ == SourceKind::Camera;
    const bool phone = sendingKind_ == SourceKind::Phone;
    const bool network = sendingKind_ == SourceKind::Network || phone;
    switch (sending_ ? s.state : FeederState::Stopped) {
        case FeederState::Waiting:
            // A network camera that is wanted (preview or a viewer) but has no picture yet is connecting.
            if (network && PreviewWanted()) return phone ? t.statusPhoneConnecting : t.statusConnecting;
            return camera || network ? t.statusWaiting : t.statusWaitingScreen;
        case FeederState::Streaming: {
            if (s.minimized) return t.statusMinimized;
            std::wstring corner;
            if (sendingInset_) {
                if (s.insetProblem) {
                    corner = t.insetProblem;
                } else {
                    wchar_t shown[200];
                    swprintf_s(shown, t.insetShown, Plain(t.corners[settings_.insetCorner]).toLower().toStdWString().c_str());
                    corner = shown;
                }
            }
            // Said after the rest: what is being done instead of the chosen background.
            if (s.backgroundProblem) {
                corner += sendingInset_ && settings_.insetCutout ? t.cutoutProblem : t.backgroundProblem;
            } else if (settings_.background == 7 && picturePixels_.empty() && Segmenter::Supported() &&
                       (sendingKind_ != SourceKind::Screen && sendingKind_ != SourceKind::Window || sendingInset_)) {
                corner += t.noPicture;
            }
            if (s.consumers <= 0) {  // on only for the preview
                swprintf_s(buffer, t.statusPreviewOnly, s.camera.c_str(), s.width, s.height);
                return buffer + corner;
            }
            swprintf_s(buffer, t.statusStreaming, s.camera.c_str(), s.width, s.height);
            std::wstring out = buffer;
            if (s.picturesPerSecond > 0) {
                swprintf_s(buffer, t.statusRate, s.picturesPerSecond);
                out += buffer;
            }
            return out + corner;
        }
        case FeederState::CameraProblem:
            if (phone && s.error == kPhoneCertChanged) return t.statusPhoneCertChanged;
            if (phone && (s.error == kPhoneWrongCode || s.error == kPhoneLocked)) return t.statusPhoneWrongCode;
            if (phone && s.error == kPhoneBusy) return t.statusPhoneBusy;
            if (phone) return t.statusPhoneProblem;
            if (network && s.error == kRtspLogin) return t.statusNetworkLogin;
            if (network && s.error == kRtspNotFound) return t.statusNetworkNotFound;
            if (network && s.error == kRtspUnreachable) return t.statusNetworkUnreachable;
            if (network) return t.statusNetworkProblem;
            swprintf_s(buffer, camera ? t.statusProblem : t.statusCaptureProblem, static_cast<unsigned>(s.error));
            return buffer;
        case FeederState::CameraMissing: return camera ? t.statusMissing : t.statusWindowGone;
        case FeederState::AlreadyRunning: return t.statusAlreadyRunning;
        case FeederState::Covered: return t.statusPaused;
        case FeederState::Stopped: break;
    }
    if (combo_->count() == 0) return t.statusNoCamera;
    return t.statusStopped;
}

// One or two words for the state, shown after "Status:" (never colour alone).
const wchar_t* MainWindow::StateWord() const {
    const Strings& t = *text_;
    if (!installed_) return t.stateProblem;
    if (!sending_) return t.stateStopped;
    if (paused_) return t.statePaused;
    switch (lastStatus_.state) {
        case FeederState::Waiting: return t.stateReady;
        case FeederState::Streaming: return lastStatus_.consumers > 0 ? t.stateSending : t.statePreview;
        case FeederState::Stopped: return t.stateStopped;
        default: return t.stateProblem;
    }
}

void MainWindow::SayStatus(const std::wstring& message, bool announce) {
    const Strings& t = *text_;
    const wchar_t* word = StateWord();
    // The dot only repeats what the word next to it says.
    const char* color = word == t.stateSending                               ? "#1f9d55"
                        : (word == t.stateReady || word == t.statePreview || word == t.statePaused) ? "#d98a0b"
                        : word == t.stateProblem                             ? "#d13438"
                                                                             : "#9aa4b4";
    dot_->setStyleSheet(QString("background: %1; border-radius: 6px;").arg(color));
    stateWord_->setText(Plain(t.statusLabel) + " " + T(word));
    status_->setText(T(message));
    status_->setAccessibleName(Plain(t.statusLabel) + " " + status_->text());
    if (tray_) tray_->setToolTip("Tumon: " + T(message));
    start_->setText(T(sending_ ? t.stop : t.start));
    start_->setEnabled(sending_ || (installed_ && combo_->count() > 0));
    pause_->setText(T(paused_ ? t.resume : t.pause));
    pause_->setVisible(sending_);
    pause_->setIcon(Glyph(paused_ ? kGlyphPlay : kGlyphPause, CurrentTheme().text, CurrentTheme().text));
    // A message that is only shown is missed by whoever does not look at the window.
    if (announce) {
        QAccessibleAnnouncementEvent event(this, status_->text());
        QAccessible::updateAccessibility(&event);
    }
}

void MainWindow::ShowStatus(bool announce) {
    SayStatus(DescribeStatus(), announce);
}

// ------------------------------------------------------------------------------------------ window

void MainWindow::ShowAndRaise() {
    setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    raise();
    activateWindow();
    SetForegroundWindow(reinterpret_cast<HWND>(winId()));
}

void MainWindow::Quit() {
    quitting_ = true;
    sending_ = false;
    ++session_;
    feeder_.Stop();
    if (tray_) tray_->hide();
    QApplication::quit();
}

// Closing hides to the notification area; Exit quits.
void MainWindow::closeEvent(QCloseEvent* event) {
    if (quitting_ || !tray_ || qApp->isSavingSession()) {
        QWidget::closeEvent(event);
        if (!quitting_) Quit();
        return;
    }
    event->ignore();
    hide();
    if (!settings_.trayHintShown) {
        tray_->showMessage(T(text_->stillRunningTitle), T(text_->stillRunningText), QSystemTrayIcon::Information);
        settings_.trayHintShown = true;
        SaveSettings(settings_);
    }
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

// Shown, hidden, resized, minimized or restored: look again once Qt has finished changing the window.
void MainWindow::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    QTimer::singleShot(0, this, [this] { UpdatePreview(); });
}
void MainWindow::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    QTimer::singleShot(0, this, [this] { UpdatePreview(); });
    combo_->setFocus();  // the tabs come first in the Tab order, but the source is what people change
    if (updatePending_) QTimer::singleShot(0, this, [this] { ShowUpdateNotice(); });
}
void MainWindow::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    QTimer::singleShot(0, this, [this] { UpdatePreview(); });
}
void MainWindow::changeEvent(QEvent* event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) QTimer::singleShot(0, this, [this] { UpdatePreview(); });
}

bool MainWindow::nativeEvent(const QByteArray& type, void* message, qintptr* result) {
    const MSG* msg = static_cast<MSG*>(message);
    if (msg->message == ShowMessageId()) {
        ShowAndRaise();
        return true;
    }
    // High contrast turned on or off.
    if (msg->message == WM_SYSCOLORCHANGE) QTimer::singleShot(0, this, [this] { ApplyThemeChoice(); });
    return QWidget::nativeEvent(type, message, result);
}

}  // namespace tumon::ui
