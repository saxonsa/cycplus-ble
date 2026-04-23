#include "MainWindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QDateTime>
#include <QGroupBox>
#include <QFrame>

// ---- helper: one dashboard cell ------------------------------------------
QWidget *MainWindow::makeStat(const QString &title, QLabel *&valueOut,
                              const QString &unit)
{
    auto *cell = new QFrame;
    cell->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    cell->setMinimumWidth(110);

    auto *vlay = new QVBoxLayout(cell);
    vlay->setContentsMargins(6, 4, 6, 4);
    vlay->setSpacing(0);

    auto *titleLbl = new QLabel(title);
    titleLbl->setAlignment(Qt::AlignCenter);
    titleLbl->setStyleSheet("color:#888; font-size:10px; font-weight:bold;");

    valueOut = new QLabel("--");
    valueOut->setAlignment(Qt::AlignCenter);
    valueOut->setStyleSheet("font-size:30px; font-weight:bold; color:#1a73e8;");

    auto *unitLbl = new QLabel(unit);
    unitLbl->setAlignment(Qt::AlignCenter);
    unitLbl->setStyleSheet("color:#aaa; font-size:10px;");

    vlay->addWidget(titleLbl);
    vlay->addWidget(valueOut);
    vlay->addWidget(unitLbl);
    return cell;
}

// ---- constructor ----------------------------------------------------------

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle("CycplusBLE - Cycling Trainer");
    resize(920, 680);

    m_ble = new BleManager(this);

    // --- Top controls ---
    m_scanBtn       = new QPushButton("Scan");
    m_connectBtn    = new QPushButton("Connect");
    m_disconnectBtn = new QPushButton("Disconnect");
    m_connectBtn->setEnabled(false);
    m_disconnectBtn->setEnabled(false);

    m_statusLabel = new QLabel("Ready");
    m_statusLabel->setStyleSheet("color: gray;");

    auto *btnBar = new QHBoxLayout;
    btnBar->addWidget(m_scanBtn);
    btnBar->addWidget(m_connectBtn);
    btnBar->addWidget(m_disconnectBtn);
    btnBar->addStretch();
    btnBar->addWidget(m_statusLabel);

    // --- Device list ---
    m_table = new QTableWidget(0, 4);
    m_table->setHorizontalHeaderLabels({"Name", "Address", "RSSI", "Services"});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setMaximumHeight(130);

    // --- Trainer dashboard ---
    auto *dashGroup = new QGroupBox("Trainer Data");
    auto *dashGrid  = new QGridLayout(dashGroup);
    dashGrid->setSpacing(8);

    dashGrid->addWidget(makeStat("POWER",    m_powerVal,   "W"),      0, 0);
    dashGrid->addWidget(makeStat("CADENCE",  m_cadenceVal, "rpm"),    0, 1);
    dashGrid->addWidget(makeStat("SPEED",    m_speedVal,   "km/h"),   0, 2);
    dashGrid->addWidget(makeStat("HEART RATE",m_hrVal,     "bpm"),    0, 3);
    dashGrid->addWidget(makeStat("DISTANCE", m_distVal,    "m"),      1, 0);
    dashGrid->addWidget(makeStat("ELAPSED",  m_timeVal,    ""),       1, 1);
    dashGrid->addWidget(makeStat("RESISTANCE",m_resVal,    "level"),  1, 2);
    // spare cell
    dashGrid->addWidget(new QWidget, 1, 3);

    // --- Log ---
    m_logView = new QTextEdit;
    m_logView->setReadOnly(true);
    m_logView->setMaximumHeight(150);
    m_logView->setStyleSheet("font-size:12px;");

    // --- Layout ---
    auto *central = new QWidget(this);
    auto *vlay    = new QVBoxLayout(central);
    vlay->addLayout(btnBar);
    vlay->addWidget(m_table);
    vlay->addWidget(dashGroup, 1);
    vlay->addWidget(m_logView);
    setCentralWidget(central);

    // --- BleManager signals ---
    connect(m_scanBtn,       &QPushButton::clicked, this, &MainWindow::onScanClicked);
    connect(m_connectBtn,    &QPushButton::clicked, this, &MainWindow::onConnectClicked);
    connect(m_disconnectBtn, &QPushButton::clicked, this, &MainWindow::onDisconnectClicked);

    connect(m_ble, &BleManager::scanStarted,       this, &MainWindow::onScanStarted);
    connect(m_ble, &BleManager::scanFinished,       this, &MainWindow::onScanFinished);
    connect(m_ble, &BleManager::deviceDiscovered,   this, &MainWindow::onDeviceDiscovered);
    connect(m_ble, &BleManager::errorOccurred,      this, &MainWindow::onError);
    connect(m_ble, &BleManager::connecting,         this, &MainWindow::onConnecting);
    connect(m_ble, &BleManager::connected,          this, &MainWindow::onConnected);
    connect(m_ble, &BleManager::disconnected,       this, &MainWindow::onDisconnected);
    connect(m_ble, &BleManager::servicesDiscovered, this, &MainWindow::onServicesDiscovered);

    // Data signals
    connect(m_ble, &BleManager::powerUpdated,       this, &MainWindow::onPowerUpdated);
    connect(m_ble, &BleManager::cadenceUpdated,     this, &MainWindow::onCadenceUpdated);
    connect(m_ble, &BleManager::speedUpdated,       this, &MainWindow::onSpeedUpdated);
    connect(m_ble, &BleManager::heartRateUpdated,   this, &MainWindow::onHeartRateUpdated);
    connect(m_ble, &BleManager::distanceUpdated,    this, &MainWindow::onDistanceUpdated);
    connect(m_ble, &BleManager::elapsedTimeUpdated, this, &MainWindow::onElapsedTimeUpdated);
    connect(m_ble, &BleManager::resistanceUpdated,  this, &MainWindow::onResistanceUpdated);
}

// ---- scan / connect slots ------------------------------------------------

void MainWindow::onScanClicked()
{
    m_table->setRowCount(0);
    log("Scanning...");
    m_scanBtn->setEnabled(false);
    m_ble->startScan(10000);
}

void MainWindow::onConnectClicked()
{
    int row = m_table->currentRow();
    if (row < 0) { log("Please select a device first."); return; }
    const auto &devs = m_ble->devices();
    if (row >= devs.size()) return;
    m_ble->connectToDevice(devs.at(row));
}

void MainWindow::onDisconnectClicked()
{
    m_ble->disconnectDevice();
}

// ---- BleManager state slots -----------------------------------------------

void MainWindow::onScanStarted()
{
    m_statusLabel->setText("Scanning...");
}

void MainWindow::onScanFinished()
{
    m_scanBtn->setEnabled(true);
    m_statusLabel->setText(QString("Found %1 device(s)").arg(m_table->rowCount()));
    log(QString("Scan finished. %1 device(s) found.").arg(m_table->rowCount()));
    m_connectBtn->setEnabled(m_table->rowCount() > 0);
}

void MainWindow::onDeviceDiscovered(const QBluetoothDeviceInfo &info)
{
    int row = m_table->rowCount();
    m_table->insertRow(row);
    m_table->setItem(row, 0, new QTableWidgetItem(
        info.name().isEmpty() ? "(Unknown)" : info.name()));
    m_table->setItem(row, 1, new QTableWidgetItem(info.address().toString()));
    m_table->setItem(row, 2, new QTableWidgetItem(QString::number(info.rssi())));
    m_table->setItem(row, 3, new QTableWidgetItem(
        QString::number(info.serviceUuids().size())));
    log(QString("[FOUND] %1  %2  RSSI:%3")
            .arg(info.name().isEmpty() ? "(Unknown)" : info.name())
            .arg(info.address().toString())
            .arg(info.rssi()));
}

void MainWindow::onError(const QString &msg)
{
    log("[ERROR] " + msg);
    m_statusLabel->setText("Error");
    m_scanBtn->setEnabled(true);
}

void MainWindow::onConnecting(const QString &id)
{
    log("[CONNECTING] " + id);
    m_statusLabel->setText("Connecting...");
    m_connectBtn->setEnabled(false);
    m_disconnectBtn->setEnabled(true);
}

void MainWindow::onConnected(const QString &id)
{
    log("[CONNECTED] " + id);
    m_statusLabel->setText("Connected: " + id);
    // Reset dashboard
    for (auto *lbl : { m_powerVal, m_cadenceVal, m_speedVal,
                       m_hrVal, m_distVal, m_timeVal, m_resVal })
        if (lbl) lbl->setText("--");
}

void MainWindow::onDisconnected()
{
    log("[DISCONNECTED]");
    m_statusLabel->setText("Disconnected");
    m_connectBtn->setEnabled(true);
    m_disconnectBtn->setEnabled(false);
    // Reset all live data labels so stale values are not shown
    const QString dash("--");
    m_powerVal->setText(dash);
    m_cadenceVal->setText(dash);
    m_speedVal->setText(dash);
    m_hrVal->setText(dash);
    m_distVal->setText(dash);
    m_timeVal->setText(dash);
    m_resVal->setText(dash);
}

void MainWindow::onServicesDiscovered(const QList<QBluetoothUuid> &services)
{
    // Known cycling services
    static const QMap<quint16, QString> knownSvc = {
        {0x1800, "Generic Access"},   {0x1801, "Generic Attribute"},
        {0x180A, "Device Info"},      {0x1816, "CSC (Speed+Cadence)"},
        {0x1818, "Cycling Power"},    {0x1826, "Fitness Machine (FTMS)"},
        {0xFE59, "Nordic DFU"},       {0x6E40, "Nordic UART"},
    };

    log(QString("[SERVICES] %1 service(s):").arg(services.size()));
    for (const auto &uuid : services) {
        quint16 uuid16 = uuid.toUInt16();
        QString name = knownSvc.value(uuid16, uuid.toString());
        log("  " + name);
    }

    int row = m_table->currentRow();
    if (row >= 0)
        m_table->setItem(row, 3,
            new QTableWidgetItem(QString::number(services.size())));
}

// ---- data slots ----------------------------------------------------------

void MainWindow::onPowerUpdated(int watts)
{
    m_powerVal->setText(QString::number(watts));
    m_powerVal->setStyleSheet("font-size:30px; font-weight:bold; color:#e63946;");
}

void MainWindow::onCadenceUpdated(double rpm)
{
    m_cadenceVal->setText(QString::number(static_cast<int>(rpm + 0.5)));
}

void MainWindow::onSpeedUpdated(double kmh)
{
    m_speedVal->setText(QString::number(kmh, 'f', 1));
}

void MainWindow::onHeartRateUpdated(int bpm)
{
    m_hrVal->setText(QString::number(bpm));
    m_hrVal->setStyleSheet("font-size:30px; font-weight:bold; color:#e63946;");
}

void MainWindow::onDistanceUpdated(int meters)
{
    if (meters >= 1000)
        m_distVal->setText(QString::number(meters / 1000.0, 'f', 2) + " km");
    else
        m_distVal->setText(QString::number(meters) + " m");
}

void MainWindow::onElapsedTimeUpdated(int seconds)
{
    m_timeVal->setText(QString("%1:%2")
        .arg(seconds / 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0')));
}

void MainWindow::onResistanceUpdated(int level)
{
    m_resVal->setText(QString::number(level));
}

// ---- helpers -------------------------------------------------------------

void MainWindow::log(const QString &msg)
{
    m_logView->append(QDateTime::currentDateTime().toString("[hh:mm:ss] ") + msg);
}
