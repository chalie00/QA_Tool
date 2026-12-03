#include "mainwindow.h"
#include "ui_mainwindow.h"  //Designer 위젯 접근 시 필요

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
    if (size_w > 0 && size_h > 0) label->setFixedSize(size_w, size_h);
    label->setAlignment(Qt::AlignCenter);
    if (grid && row >= 0 && col >= 0) grid->addWidget(label, row, col);

    return label;
}

QLineEdit* createEdit(QWidget* parent, const QString& name, const QString& accessibleName, int width, int row,
                                                int column, QGridLayout* grid = nullptr) {
    auto* edit = new QLineEdit(parent);
    edit->setObjectName(name);
    edit->setAccessibleName(accessibleName);
    edit->setFixedSize(width, lblHeight);

    grid->addWidget(edit, row, column);
    return edit;
}
}  // End Of Namespace

void MainWindow::mainLayout_Init() {
    // 최소 크기만 제한하고 확대는 허용
    setMinimumSize(1280, 720);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);

    // 일반 창 상태의 초기 크기
    resize(1280, 720);

    // Set Layout Margin
    const auto layouts = findChildren<QLayout*>();
    for (QLayout* layout : layouts) {
        layout->setContentsMargins(3, 3, 3, 3);
        layout->setSpacing(4);
    }
    ui->verticalLayout->setAlignment(Qt::AlignTop);

    if (QLayout* layout = ui->centralwidget->layout()) {
        layout->setContentsMargins(1, 1, 1, 1);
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
    ptzPanel = new QWidget(group);
    ptzPanel->setObjectName("ptzPanel");
    auto* grid = new QGridLayout(ptzPanel);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(2);

    createBtn(ptzPanel, ":/icons/up.svg", {}, 48, 48, 32, 32, 0, 1, grid);
    createBtn(ptzPanel, ":/icons/down.svg", {}, 48, 48, 32, 32, 2, 1, grid);
    createBtn(ptzPanel, ":/icons/left.svg", {}, 48, 48, 32, 32, 1, 0, grid);
    createBtn(ptzPanel, ":/icons/right.svg", {}, 48, 48, 32, 32, 1, 2, grid);
    m_buttonAutoFocus = createBtn(ptzPanel, ":/icons/auto-focus.svg", {}, 48, 48, 32, 32, 1, 1, grid);

    ptzPanel->setFixedSize(grid->sizeHint());

    m_buttonZoomIn = createBtn(group, ":/icons/zoom-in.svg", "btnZoomIn");
    m_buttonZoomOut = createBtn(group, ":/icons/zoom-out.svg", "btnZoomOut");
    m_buttonFocusFar = createBtn(group, ":/icons/focus-far.svg", "btnFocusFar");
    m_buttonFocusNear = createBtn(group, ":/icons/focus-near.svg", "btnFocusNear");

    //*****************************************  PTZ LayOut Set  *******************************************
    auto* ptzArea = new QFrame(group);
    ptzArea->setObjectName("ptzControlArea");

    auto* ptzLayout = new QGridLayout(ptzArea);
    ptzLayout->setContentsMargins(6, 6, 6, 6);
    ptzLayout->setSpacing(ptzUISpace);

    const int buttonWidth = (ptzPanel->width() - ptzUISpace) / 2;

    for (auto* button : {m_buttonZoomIn, m_buttonZoomOut, m_buttonFocusFar, m_buttonFocusNear}) {
        button->setFixedSize(buttonWidth, zfHeight);
        button->setIconSize(QSize(24, 24));
    }

    ptzLayout->addWidget(ptzPanel, 0, 0, 1, 2);
    ptzLayout->addWidget(m_buttonZoomIn, 1, 0);
    ptzLayout->addWidget(m_buttonZoomOut, 1, 1);
    ptzLayout->addWidget(m_buttonFocusFar, 2, 0);
    ptzLayout->addWidget(m_buttonFocusNear, 2, 1);

    // 창을 늘려도 왼쪽 영역의 폭은 유지
    ptzArea->setFixedWidth(ptzLayout->sizeHint().width());

    return ptzArea;
}

void MainWindow::lensDetailCtrl_Init() {
    auto* group = ui->lensControlGroup;
    constexpr int width = 50;
    constexpr int height = 40;

    m_lensDetailsPanel = new QWidget(group);
    m_lensDetailsPanel->setObjectName("lensDetailsPanel");
    auto* detailsGrid = new QGridLayout(m_lensDetailsPanel);
    detailsGrid->setContentsMargins(0, 0, 0, 0);
    detailsGrid->setSpacing(ptzUISpace);

    // Zoom, Position Label
    createLbl(m_lensDetailsPanel, tr("POS."), "lblLensPos", lblWidth, lblHeight, 0, 1, detailsGrid);
    createLbl(m_lensDetailsPanel, tr("SPD."), "lblLensSpd", lblWidth*4/5, lblHeight, 0, 2, detailsGrid);
    createLbl(m_lensDetailsPanel, tr("Zoom"), "lblZoom", 40, lblHeight, 1, 0, detailsGrid);
    createLbl(m_lensDetailsPanel, tr("Focus"), "lblFocus", 40, lblHeight, 2, 0, detailsGrid);

    //Zoom Position Text Edit
    m_zoomPosEdit = createEdit(m_lensDetailsPanel, "editZoomPos", tr("Zoom position"), lblWidth, 1, 1, detailsGrid);
    m_zoomSpdEdit = createEdit(m_lensDetailsPanel, "editZoomSpd", tr("Zoom speed"), lblWidth*4/5, 1, 2, detailsGrid);
    m_focusPosEdit = createEdit(m_lensDetailsPanel, "editFocusPos", tr("Focus position"), lblWidth, 2, 1, detailsGrid);
    m_focusSpdEdit = createEdit(m_lensDetailsPanel, "editFocusSpd", tr("Focus speed"), lblWidth*4/5, 2, 2, detailsGrid);

    m_lensDetailsPanel->setFixedSize(detailsGrid->sizeHint());
}

void MainWindow::createCamCtrl_Init() {
    auto* group = ui->lensControlGroup;
    auto* ptzArea = ptzUI_Init();
    lensDetailCtrl_Init();

    // 오른쪽: 입력창 및 기타 기능 영역
    auto* otherArea = new QFrame(group);
    otherArea->setObjectName("otherFunctionsArea");
    otherArea->setMinimumWidth(280);

    auto* otherLayout = new QVBoxLayout(otherArea);
    otherLayout->setContentsMargins(6, 6, 6, 6);
    otherLayout->setSpacing(ptzUISpace);

    // 기존 위치·속도 입력 표를 왼쪽 위에 배치
    otherLayout->addWidget(m_lensDetailsPanel, 0, Qt::AlignLeft);

    // 추가 기능은 이 위치에 addWidget()으로 넣으면 됩니다.
    otherLayout->addStretch();

    // 두 영역을 가로로 배치
    auto* mainLayout = new QHBoxLayout(group);
    mainLayout->setContentsMargins(frameMargin, frameMargin, frameMargin, frameMargin);
    mainLayout->setSpacing(8);

    mainLayout->addWidget(ptzArea, 0);
    mainLayout->addWidget(otherArea, 1);
}

void MainWindow::allUI_Init() {
    // int monitor_w = QApplication::primaryScreen()->availableGeometry().width();
    // int monitor_h = QApplication::primaryScreen()->availableGeometry().height();
    // int oper_m_w = 1920 < monitor_w ? 1920 : monitor_w;
    // int oper_m_h = 1080 < monitor_h ? 1080 : monitor_h;
    // setFixedSize(oper_m_w, oper_m_h);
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
    createCamCtrl_Init();
}

