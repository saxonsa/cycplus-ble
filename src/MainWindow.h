#pragma once

#include <QMainWindow>
#include <QTableWidget>
#include <QPushButton>
#include <QTextEdit>
#include <QLabel>
#include <QBluetoothDeviceInfo>
#include "BleManager.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onScanClicked();
    void onConnectClicked();
    void onDisconnectClicked();

    // BleManager state
    void onScanStarted();
    void onScanFinished();
    void onDeviceDiscovered(const QBluetoothDeviceInfo &info);
    void onError(const QString &msg);
    void onConnecting(const QString &id);
    void onConnected(const QString &id);
    void onDisconnected();
    void onServicesDiscovered(const QList<QBluetoothUuid> &services);

    // Real-time data
    void onPowerUpdated(int watts);
    void onCadenceUpdated(double rpm);
    void onSpeedUpdated(double kmh);
    void onHeartRateUpdated(int bpm);
    void onDistanceUpdated(int meters);
    void onElapsedTimeUpdated(int seconds);
    void onResistanceUpdated(int level);

private:
    void log(const QString &msg);
    QWidget *makeStat(const QString &title, QLabel *&valueOut,
                      const QString &unit = QString());

    BleManager      *m_ble;
    QTableWidget    *m_table;
    QPushButton     *m_scanBtn;
    QPushButton     *m_connectBtn;
    QPushButton     *m_disconnectBtn;
    QTextEdit       *m_logView;
    QLabel          *m_statusLabel;

    // Dashboard value labels
    QLabel *m_powerVal    = nullptr;
    QLabel *m_cadenceVal  = nullptr;
    QLabel *m_speedVal    = nullptr;
    QLabel *m_hrVal       = nullptr;
    QLabel *m_distVal     = nullptr;
    QLabel *m_timeVal     = nullptr;
    QLabel *m_resVal      = nullptr;
};

