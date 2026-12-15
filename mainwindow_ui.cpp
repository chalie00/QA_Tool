#include "mainwindow.h"
#include "ui_mainwindow.h"  //Designer 위젯 접근 시 필요
#include "customdesign.h"

#include <QWidget>
#include <QLayout>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QGroupBox>
#include <QTreeWidget>
#include <QHeaderView>
#include <QIcon>
#include <QFrame>
#include <QFile>
#include <QDebug>
#include <QComboBox>
#include <QList>
#include <QPair>
#include <QAbstractButton>
#include <QPainter>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QSlider>

namespace {
constexpr int frameMargin = 3;
constexpr int ptzUISpace = 4;
constexpr int zfHeight = 26;
constexpr int lblHeight = 28;
constexpr int lblWidth = 50;
constexpr int LensPositionEditWidth = 120;
constexpr int LensMinimumWidth = 280;

QPushButton* createBtn(QWidget* parent, const QString& icon, const QString& name = QString(), int size_w = -1, int size_h = -1,
                       int icon_w = -1, int icon_h = -1, int row = -1, int col = -1, QGridLayout* grid = nullptr) {
    auto* button = new QPushButton(parent);

    if (!name.isEmpty()) button->setObjectName(name);
    if (size_w > 0 && size_h > 0) button->setFixedSize(size_w, size_h);
    if (icon_w > 0 && icon_h > 0) button->setIconSize(QSize(icon_w, icon_h));
    button->setIcon(QIcon(icon));
    if (grid && row >= 0 && col >= 0) grid->addWidget(button, row, col);

    return button;
}

QLabel* createLbl(QWidget* parent, const QString& text, const QString& name = QString(), int size_w = -1, int size_h = -1,
                  int row = -1, int col = -1, QGridLayout* grid = nullptr) {
    auto* label = new QLabel(text, parent);
    if (!name.isEmpty()) label->setObjectName(name);
    if (size_w > 0) {
        label->setFixedWidth(qMax(size_w, label->sizeHint().width() + 8));
    }

    if (size_h > 0) {
        label->setFixedHeight(size_h);
    }
    label->setAlignment(Qt::AlignCenter);
    if (grid && row >= 0 && col >= 0) grid->addWidget(label, row, col);

    return label;
}

QLineEdit* createEdit(QWidget* parent, const QString& name, const QString& accessibleName, int width, int row, int column,
                      QGridLayout* grid = nullptr) {
    auto* edit = new QLineEdit(parent);
    edit->setObjectName(name);
    edit->setAccessibleName(accessibleName);
    edit->setFixedSize(width, lblHeight);

    grid->addWidget(edit, row, column);
    return edit;
}

QSlider* createSlider(QWidget* parent, const QString& name, int rangeS, int rangeE, int width, int row, int column,
                      QGridLayout* grid = nullptr) {
    auto* slider = new QSlider(Qt::Horizontal, parent);
    slider->setObjectName(name);
    slider->setRange(rangeS, rangeE);
    slider->setSingleStep(1);
    slider->setTickInterval(1);
    slider->setTickPosition(QSlider::TicksBelow);
    slider->setMinimumWidth(width);
    slider->setValue(5);

    auto* sliderValue = new QLabel(QString::number(slider->value()), parent);
    sliderValue->setFixedWidth(24);
    sliderValue->setAlignment(Qt::AlignCenter);
    QObject::connect(slider, &QSlider::valueChanged, sliderValue,
                     [sliderValue](int value) { sliderValue->setText(QString::number(value)); });

    grid->addWidget(slider, row, column);
    grid->addWidget(sliderValue, row, column + 1);

    return slider;
};

QFrame* createVerticalSeparator(QWidget* parent) {
    auto* line = new QFrame(parent);

    line->setObjectName("controlSeparator");
    line->setFrameShape(QFrame::NoFrame);

    // 폭 1픽셀, 높이는 레이아웃에 맞춰 확장
    line->setFixedWidth(1);
    line->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    line->setStyleSheet(
        "QFrame#controlSeparator {"
        "    background-color: #C7CFD9;"
        "    border: none;"
        "}");

    return line;
}
}  // End Of Namespace

void MainWindow::mainLayout_Init() {
    const QSize initialSize(1280, 720);
    const QSize minimumVideoSize(320, 180);
    const QSize unlimitedSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    // 창 크기 설정
    setMinimumSize(initialSize);
    setMaximumSize(unlimitedSize);
    resize(initialSize);

    // 현재 생성된 레이아웃의 기본 여백과 간격
    for (QLayout* layout : findChildren<QLayout*>()) {
        layout->setContentsMargins(3, 3, 3, 3);
        layout->setSpacing(4);
    }

    // 남는 세로 공간은 영상 영역에 배정
    ui->verticalLayout->setStretch(0, 1);
    ui->verticalLayout->setStretch(1, 0);

    // 중앙 영역 여백
    if (QLayout* layout = ui->centralwidget->layout()) {
        layout->setContentsMargins(1, 1, 1, 1);
    }

    // 영상 영역은 최소 크기 이상에서 자유롭게 조절
    ui->frameVideo->setMaximumSize(unlimitedSize);
    ui->frameVideo->setMinimumSize(minimumVideoSize);
    ui->frameVideo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 영상 영역 내부 여백 제거
    if (QLayout* layout = ui->frameVideo->layout()) {
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
    }
}

void MainWindow::camConnect_Init() {
    // Set QlineEdit
    const auto settiongG_qLines = ui->settingsGroup->findChildren<QLineEdit*>();
    for (QLineEdit* edit : settiongG_qLines) {
        edit->setFixedWidth(120);
    }

    // Align the text in Model Combo box
    ui->combo_Model->setEditable(true);
    ui->combo_Model->setFixedSize(100, 30);
    ui->combo_Model->lineEdit()->setReadOnly(true);
    ui->combo_Model->lineEdit()->setAlignment(Qt::AlignCenter);
    ui->combo_Model->setCompleter(nullptr);
    for (int i = 0; i < ui->combo_Model->count(); i++) {
        ui->combo_Model->setItemData(i, Qt::AlignCenter, Qt::TextAlignmentRole);
    }
}

QFrame* MainWindow::ptzUI_Init() {
    // PTZ UI
    auto* group = ui->lensControlGroup;
    m_ptzPanel = new QWidget(group);
    m_ptzPanel->setObjectName("ptzPanel");
    auto* grid = new QGridLayout(m_ptzPanel);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(2);

    createBtn(m_ptzPanel, ":/icons/up.svg", {}, 48, 48, 32, 32, 0, 1, grid);
    createBtn(m_ptzPanel, ":/icons/down.svg", {}, 48, 48, 32, 32, 2, 1, grid);
    createBtn(m_ptzPanel, ":/icons/left.svg", {}, 48, 48, 32, 32, 1, 0, grid);
    createBtn(m_ptzPanel, ":/icons/right.svg", {}, 48, 48, 32, 32, 1, 2, grid);
    m_BtnAutoFocus = createBtn(m_ptzPanel, ":/icons/auto-focus.svg", {}, 48, 48, 32, 32, 1, 1, grid);

    m_ptzPanel->setFixedSize(grid->sizeHint());

    // Zoom
    m_BtnZoomIn = createBtn(group, ":/icons/zoom-in.svg", "btnZoomIn");
    m_BtnZoomOut = createBtn(group, ":/icons/zoom-out.svg", "btnZoomOut");
    m_BtnFocusFar = createBtn(group, ":/icons/focus-far.svg", "btnFocusFar");
    m_BtnFocusNear = createBtn(group, ":/icons/focus-near.svg", "btnFocusNear");

    //*****************************************  PTZ LayOut Set  *******************************************
    auto* ptzArea = new QFrame(group);
    ptzArea->setObjectName("ptzControlArea");

    auto* ptzLayout = new QGridLayout(ptzArea);
    ptzLayout->setContentsMargins(3, 3, 3, 3);
    ptzLayout->setSpacing(ptzUISpace);

    const int buttonWidth = (m_ptzPanel->width() - ptzUISpace) / 2;

    for (auto* button : {m_BtnZoomIn, m_BtnZoomOut, m_BtnFocusFar, m_BtnFocusNear}) {
        button->setFixedSize(buttonWidth, zfHeight);
        button->setIconSize(QSize(24, 24));
    }

    ptzLayout->addWidget(m_ptzPanel, 0, 0, 1, 2);
    ptzLayout->addWidget(m_BtnZoomIn, 1, 0);
    ptzLayout->addWidget(m_BtnZoomOut, 1, 1);
    ptzLayout->addWidget(m_BtnFocusFar, 2, 0);
    ptzLayout->addWidget(m_BtnFocusNear, 2, 1);

    // 창을 늘려도 왼쪽 영역의 폭은 유지
    ptzArea->setFixedWidth(ptzLayout->sizeHint().width());

    return ptzArea;
}

QWidget* MainWindow::lensDetailCtrl_Init(QWidget* parent) {
    auto* detailBase = new QWidget(parent);
    detailBase->setObjectName("lensDetailsArea");

    auto* layout = new QVBoxLayout(detailBase);

    // ptzArea의 여백과 동일하게 설정
    layout->setContentsMargins(0, 3, 0, 3);
    layout->setSpacing(ptzUISpace);

    // 1. POS/SPD 영역
    auto* infoBase = new QWidget(detailBase);
    infoBase->setFixedHeight(m_ptzPanel->height());

    auto* detailsGrid = new QGridLayout(infoBase);
    detailsGrid->setContentsMargins(0, 0, 0, 0);
    detailsGrid->setSpacing(ptzUISpace);

    createLbl(infoBase, tr("POS."), "lblLensPos", lblWidth, lblHeight, 0, 1, detailsGrid);
    createLbl(detailBase, tr("SPD."), "lblLensSpd", lblWidth * 4 / 5, lblHeight, 0, 2, detailsGrid);
    createLbl(detailBase, tr("Zoom"), "lblZoom", 40, lblHeight, 1, 0, detailsGrid);
    createLbl(detailBase, tr("Focus"), "lblFocus", 40, lblHeight, 2, 0, detailsGrid);

    // // Zoom Position Text Edit
    m_zoomPosEdit = createEdit(detailBase, "editZoomPos", tr("Zoom position"), lblWidth, 1, 1, detailsGrid);
    m_zoomSpdEdit = createEdit(detailBase, "editZoomSpd", tr("Zoom speed"), lblWidth * 4 / 5, 1, 2, detailsGrid);
    m_focusPosEdit = createEdit(detailBase, "editFocusPos", tr("Focus position"), lblWidth, 2, 1, detailsGrid);
    m_focusSpdEdit = createEdit(detailBase, "editFocusSpd", tr("Focus speed"), lblWidth * 4 / 5, 2, 2, detailsGrid);

    // 입력칸은 위에 모으고 남는 공간은 아래에 배치
    detailsGrid->setRowStretch(3, 1);
    layout->addWidget(infoBase);

    // 2. D-Zoom 영역
    m_BtnDZoomIn = createBtn(detailBase, ":/icons/digital-zoom-in.svg", "btnDZoomIn");
    m_BtnDZoomOut = createBtn(detailBase, ":/icons/digital-zoom-out.svg", "btnDZoomOut");
    m_dzoomEdit = new QLineEdit("X1", detailBase);
    m_dzoomEdit->setFixedWidth(30);
    m_dzoomEdit->setReadOnly(true);
    m_dzoomEdit->setAlignment(Qt::AlignCenter);

    m_BtnDZoomIn->setFixedSize(m_BtnZoomIn->size());
    m_BtnDZoomOut->setFixedSize(m_BtnZoomOut->size());

    m_BtnDZoomIn->setIconSize(m_BtnZoomIn->iconSize());
    m_BtnDZoomOut->setIconSize(m_BtnZoomOut->iconSize());

    auto* digitalZoomLayout = new QHBoxLayout;
    digitalZoomLayout->setContentsMargins(0, 0, 0, 0);
    digitalZoomLayout->setSpacing(ptzUISpace);
    digitalZoomLayout->addWidget(m_BtnDZoomIn);
    digitalZoomLayout->addWidget(m_BtnDZoomOut);
    digitalZoomLayout->addWidget(m_dzoomEdit);
    digitalZoomLayout->addStretch();

    layout->addLayout(digitalZoomLayout);
    layout->addSpacing(ptzUISpace + zfHeight);

    detailBase->setFixedSize(layout->sizeHint());
    return detailBase;
}

QWidget* MainWindow::camFunc_Init(QWidget* parent) {
    auto* funcBase = new QWidget(parent);
    funcBase->setObjectName("cameraFunctionsArea");

    auto* grid = new QGridLayout(funcBase);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(2);
    grid->setVerticalSpacing(2);

    int width = 60;
    int height = 24;

    // Calibration ComboBox
    auto* calLbl = createLbl(funcBase, tr("Cali.Mode"), "lblCaliMode", width, height, 0, 0, grid);
    m_calMode = new QComboBox(funcBase);
    m_calMode->setObjectName("caliMode");
    const QList<QPair<QString, int>> caliModeList = {{tr("Manual"), 1}, {tr("Auto"), 2}, {tr("Interval"), 3}};
    for (const auto& mode : caliModeList) {
        m_calMode->addItem(mode.first, mode.second);
    }
    m_calMode->setMinimumWidth(width);
    m_calMode->setCurrentIndex(0);

    // Image Mode Combox
    auto* imgModeLbl = createLbl(funcBase, tr("Image Mode"), "lblImageMode", width, height, 1, 0, grid);
    m_colorMode = new QComboBox(funcBase);
    m_colorMode->setObjectName("Image Mode");
    const QList<QPair<QString, int>> imageModeList = {{tr("White Hot"), 1}, {tr("Black Hot"), 2}, {tr("Red Hot"), 3},
                                                      {tr("Ironbow"), 4},   {tr("Rainbow"), 5},   {tr("Night"), 6},
                                                      {tr("Medical"), 7}};
    for (const auto& mode : imageModeList) {
        m_colorMode->addItem(mode.first, mode.second);
    }
    m_colorMode->setMinimumWidth(width);
    m_colorMode->setCurrentIndex(0);

    // Mirror, Flip, DIS
    auto* mirrorLbl = createLbl(funcBase, tr("Mirror"), "lblMirror", width, height, 2, 0, grid);
    m_mirrorBtn = new ToggleSwitch(funcBase);
    m_mirrorBtn->setObjectName("mirrorSwitch");
    m_mirrorBtn->setAccessibleName(tr("Mirror"));
    m_mirrorBtn->setFixedSize(50, height);

    auto* flipLbl = createLbl(funcBase, tr("Flip"), "lblflip", width, height, 3, 0, grid);
    m_flipBtn = new ToggleSwitch(funcBase);
    m_flipBtn->setObjectName("flipSwitch");
    m_flipBtn->setAccessibleName(tr("flip"));
    m_flipBtn->setFixedSize(50, height);

    auto* disLbl = createLbl(funcBase, tr("DIS"), "disflip", width, height, 4, 0, grid);
    m_disBtn = new ToggleSwitch(funcBase);
    m_disBtn->setObjectName("disSwitch");
    m_disBtn->setAccessibleName(tr("dis"));
    m_disBtn->setFixedSize(50, height);

    // Brightness, Contrast, Gamma, Detail En., 2DNR, 3DNR
    createLbl(funcBase, tr("BRT."), "lblBrightness", width, height, 0, 3, grid);
    createLbl(funcBase, tr("CONT."), "lblContrast", width, height, 1, 3, grid);
    createLbl(funcBase, tr("Gamma"), "lblGamma", width, height, 2, 3, grid);
    createLbl(funcBase, tr("Detail EN."), "lblDetail", width, height, 3, 3, grid);
    createLbl(funcBase, tr("2D NR"), "lbl2DNR", width, height, 4, 3, grid);
    createLbl(funcBase, tr("3D NR"), "lbl3DNR", width, height, 5, 3, grid);

    m_brightnessSlider = createSlider(funcBase, "brightnessSlider", 0, 10, 100, 0, 4, grid);
    m_contrastSlider = createSlider(funcBase, "contrastSlider", 0, 10, 100, 1, 4, grid);
    m_gammaSlider = createSlider(funcBase, "gammaSlider", 0, 10, 100, 2, 4, grid);
    m_DeEnSlider = createSlider(funcBase, "DeEnSlider", 0, 10, 100, 3, 4, grid);
    m_2DNRSlider = createSlider(funcBase, "2DNRSlider", 0, 10, 100, 4, 4, grid);
    m_3DNRSlider = createSlider(funcBase, "3DNRSlider", 0, 10, 100, 5, 4, grid);

    // Refresh, Save, Reboot, Init
    const auto geneOtherBtn = [funcBase](const QString& text, const QString& objName) {
        auto* btn = new QPushButton(text, funcBase);
        btn->setObjectName(objName);
        btn->setFixedSize(80, 24);
        return btn;
    };
    m_BtnRefresh = geneOtherBtn("Refresh", "refreshBtn");
    m_BtnSave = geneOtherBtn("Save", "saveBtn");
    m_BtnReboot = geneOtherBtn("Reset", "rebootingBtn");
    m_BtnInit = geneOtherBtn("Init", "initBtn");
    m_BtnSwCap = geneOtherBtn("SW. Cap", "swCapBtn");
    m_BtnStreamCap = geneOtherBtn("Stream. Cap", "streamCapBtn");
    m_BtnRecording = geneOtherBtn("Recording", "recordBtn");

    auto* refreshSaveLayout = new QGridLayout;
    refreshSaveLayout->setContentsMargins(0, 0, 0, 0);
    refreshSaveLayout->setSpacing(2);

    refreshSaveLayout->addWidget(m_BtnRefresh, 0, 0);
    refreshSaveLayout->addWidget(m_BtnSave, 0, 1);
    refreshSaveLayout->addWidget(m_BtnReboot, 1, 0);
    refreshSaveLayout->addWidget(m_BtnInit, 1, 1);
    refreshSaveLayout->addWidget(m_BtnSwCap, 2, 0);
    refreshSaveLayout->addWidget(m_BtnStreamCap, 2, 1);
    refreshSaveLayout->addWidget(m_BtnRecording, 3, 0);

    grid->addWidget(m_calMode, 0, 1);
    grid->addWidget(m_colorMode, 1, 1);
    grid->addWidget(m_mirrorBtn, 2, 1);
    grid->addWidget(m_flipBtn, 3, 1);
    grid->addWidget(m_disBtn, 4, 1);
    grid->addLayout(refreshSaveLayout, 1, 7, 4, 1, Qt::AlignTop);
    // 구분선 주변 여유 공간
    grid->setColumnMinimumWidth(2, 8);
    grid->setColumnMinimumWidth(6, 8);
    // 세 번째 구분선: 보정·컬러 설정과 슬라이더 사이
    grid->addWidget(createVerticalSeparator(funcBase), 0, 2, 6, 1, Qt::AlignHCenter);
    // 네 번째 구분선: 슬라이더 값과 기능 버튼 사이
    grid->addWidget(createVerticalSeparator(funcBase), 0, 6, 6, 1, Qt::AlignHCenter);

    return funcBase;
}

void MainWindow::camCtrlLayout_Init() {
    auto* group = ui->lensControlGroup;

    auto* detailFuncArea = new QFrame(group);
    detailFuncArea->setObjectName("detailFuncArea");
    detailFuncArea->setMinimumWidth(280);

    auto* vertiLayout = new QVBoxLayout(detailFuncArea);
    vertiLayout->setContentsMargins(3, 3, 3, 3);

    auto* horiLayout = new QHBoxLayout;
    horiLayout->setContentsMargins(0, 0, 0, 0);
    horiLayout->setSpacing(6);

    auto* ptzArea = ptzUI_Init();
    auto* lensDetailArea = lensDetailCtrl_Init(detailFuncArea);
    auto* camFuncArea = camFunc_Init(detailFuncArea);
    horiLayout->addWidget(lensDetailArea, 0, Qt::AlignTop);
    // 두 번째 구분선
    horiLayout->addWidget(createVerticalSeparator(detailFuncArea));
    horiLayout->addWidget(camFuncArea, 0, Qt::AlignTop);

    vertiLayout->addLayout(horiLayout);
    horiLayout->addStretch();

    auto* mainLayout = new QHBoxLayout(group);
    mainLayout->setContentsMargins(frameMargin, frameMargin, frameMargin, frameMargin);
    mainLayout->setSpacing(8);

    mainLayout->addWidget(ptzArea, 0);
    // 첫 번째 구분선
    mainLayout->addWidget(createVerticalSeparator(group));
    mainLayout->addWidget(detailFuncArea, 2);

    detailFuncArea->setMinimumSize(vertiLayout->minimumSize());
    mainLayout->activate();
    group->setMinimumSize(group->minimumSizeHint());
}

void MainWindow::allUI_Init() {
    // TODO Implement comboBox for Tcp/Serial
    mainLayout_Init();
    camConnect_Init();

    ui->cameraInfoTree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    ui->cameraInfoTree->header()->setSectionResizeMode(1, QHeaderView::Stretch);

    for (const QString& title :
         {tr("Alarm"), tr("Status"), tr("Temperature"), tr("Identification"), tr("Version 1"), tr("Version 2")}) {
        new QTreeWidgetItem(ui->cameraInfoTree, QStringList{title, ("-")});
    }
    ui->cameraInfoTree->topLevelItem(0)->setToolTip(
        0, tr("Fixed lenses may report a lens fault and autofocus unavailable, per ICD."));

    // Style 적용
    QFile styleFile(":/styles/control.qss");
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString controlStyle = QString::fromUtf8(styleFile.readAll());
        // .ui 파일에 있는 기존 스타일에 추가
        setStyleSheet(styleSheet() + QStringLiteral("\n") + controlStyle);
    } else {
        qWarning() << "Cannot load control.qss:" << styleFile.errorString();
    }

    resetCamInfo();
    camCtrlLayout_Init();
}
