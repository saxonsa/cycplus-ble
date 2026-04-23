#pragma once

#include <QObject>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QLowEnergyCharacteristic>
#include <QList>
#include <QPointer>

class BleManager : public QObject
{
    Q_OBJECT
public:
    explicit BleManager(QObject *parent = nullptr);
    ~BleManager() override;

    void startScan(int timeoutMs = 10000);
    void stopScan();
    void connectToDevice(const QBluetoothDeviceInfo &info);
    void disconnectDevice();

    const QList<QBluetoothDeviceInfo> &devices() const { return m_devices; }

signals:
    void scanStarted();
    void scanFinished();
    void deviceDiscovered(const QBluetoothDeviceInfo &info);
    void errorOccurred(const QString &msg);
    void connecting(const QString &id);
    void connected(const QString &id);
    void disconnected();
    void servicesDiscovered(const QList<QBluetoothUuid> &services);

    // Real-time trainer data
    void powerUpdated(int watts);
    void cadenceUpdated(double rpm);
    void speedUpdated(double kmh);
    void heartRateUpdated(int bpm);
    void distanceUpdated(int meters);
    void elapsedTimeUpdated(int seconds);
    void resistanceUpdated(int level);

private slots:
    void onDeviceDiscovered(const QBluetoothDeviceInfo &info);
    void onScanFinished();
    void onScanError(QBluetoothDeviceDiscoveryAgent::Error error);
    void onControllerConnected();
    void onControllerDisconnected();
    void onControllerError(QLowEnergyController::Error error);
    void onServiceDiscoveryFinished();
    void onServiceStateChanged(QLowEnergyService::ServiceState state);
    void onCharacteristicChanged(const QLowEnergyCharacteristic &c,
                                 const QByteArray &data);

private:
    void subscribeService(const QBluetoothUuid &serviceUuid);
    void enableNotification(QLowEnergyService *svc,
                            const QBluetoothUuid &charUuid);
    void parseCscMeasurement(const QByteArray &data);
    void parsePowerMeasurement(const QByteArray &data);
    void parseFtmsIndoorBike(const QByteArray &data);

    QBluetoothDeviceDiscoveryAgent *m_agent     = nullptr;
    QPointer<QLowEnergyController>  m_controller;
    QList<QBluetoothDeviceInfo>     m_devices;
    QList<QLowEnergyService*>       m_services;

    // CSC delta state (16-bit wrap-around safe)
    bool     m_cscWheelValid    = false;
    quint32  m_cscPrevWheelRevs = 0;
    quint16  m_cscPrevWheelTime = 0;
    bool     m_cscCrankValid    = false;
    quint16  m_cscPrevCrankRevs = 0;
    quint16  m_cscPrevCrankTime = 0;

    // Power service crank delta state
    bool     m_pwrCrankValid    = false;
    quint16  m_pwrPrevCrankRevs = 0;
    quint16  m_pwrPrevCrankTime = 0;

    // Default 700c road tire ~2096 mm circumference
    static constexpr double WHEEL_CIRCUMFERENCE_M = 2.096;
};
