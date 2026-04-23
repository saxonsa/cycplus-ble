#include "BleManager.h"
#include <QLowEnergyDescriptor>
#include <QtEndian>

// ---- GATT UUIDs -----------------------------------------------------------
static const QBluetoothUuid SVC_CSC  (quint16(0x1816)); // Cycling Speed & Cadence
static const QBluetoothUuid SVC_PWR  (quint16(0x1818)); // Cycling Power
static const QBluetoothUuid SVC_FTMS (quint16(0x1826)); // Fitness Machine

static const QBluetoothUuid CHR_CSC_MEAS      (quint16(0x2A5B));
static const QBluetoothUuid CHR_PWR_MEAS      (quint16(0x2A63));
static const QBluetoothUuid CHR_FTMS_BIKE     (quint16(0x2AD2)); // Indoor Bike Data

static const QBluetoothUuid CCCD              (quint16(0x2902));

// ---- constructor / destructor ---------------------------------------------

BleManager::BleManager(QObject *parent) : QObject(parent)
{
    m_agent = new QBluetoothDeviceDiscoveryAgent(this);
    m_agent->setLowEnergyDiscoveryTimeout(10000);
    connect(m_agent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BleManager::onDeviceDiscovered);
    connect(m_agent, &QBluetoothDeviceDiscoveryAgent::finished,
            this, &BleManager::onScanFinished);
    connect(m_agent, &QBluetoothDeviceDiscoveryAgent::canceled,
            this, &BleManager::onScanFinished);
    connect(m_agent,
            QOverload<QBluetoothDeviceDiscoveryAgent::Error>::of(
                &QBluetoothDeviceDiscoveryAgent::errorOccurred),
            this, &BleManager::onScanError);
}

BleManager::~BleManager()
{
    disconnectDevice();
}

// ---- public ---------------------------------------------------------------

void BleManager::startScan(int timeoutMs)
{
    auto supported = QBluetoothDeviceDiscoveryAgent::supportedDiscoveryMethods();
    if (!(supported & QBluetoothDeviceDiscoveryAgent::LowEnergyMethod)) {
        emit errorOccurred("BLE scanning is not supported. Make sure Bluetooth is enabled "
                           "in Windows Settings and the Bluetooth service is running.");
        return;
    }
    m_devices.clear();
    m_agent->setLowEnergyDiscoveryTimeout(timeoutMs);
    m_agent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    emit scanStarted();
}

void BleManager::stopScan()
{
    m_agent->stop();
}

void BleManager::connectToDevice(const QBluetoothDeviceInfo &info)
{
    qDeleteAll(m_services);
    m_services.clear();

    if (m_controller) {
        m_controller->disconnectFromDevice();
        m_controller->deleteLater();
        m_controller = nullptr;
    }

    m_cscWheelValid = m_cscCrankValid = m_pwrCrankValid = false;

    m_controller = QLowEnergyController::createCentral(info, this);
    connect(m_controller, &QLowEnergyController::connected,
            this, &BleManager::onControllerConnected);
    connect(m_controller, &QLowEnergyController::disconnected,
            this, &BleManager::onControllerDisconnected);
    connect(m_controller,
            QOverload<QLowEnergyController::Error>::of(
                &QLowEnergyController::errorOccurred),
            this, &BleManager::onControllerError);
    connect(m_controller, &QLowEnergyController::discoveryFinished,
            this, &BleManager::onServiceDiscoveryFinished);

    emit connecting(info.address().toString());
    m_controller->connectToDevice();
}

void BleManager::disconnectDevice()
{
    qDeleteAll(m_services);
    m_services.clear();
    if (m_controller) {
        m_controller->disconnectFromDevice();
        m_controller->deleteLater();
        m_controller = nullptr;
    }
}

// ---- scan slots -----------------------------------------------------------

void BleManager::onDeviceDiscovered(const QBluetoothDeviceInfo &info)
{
    if (!(info.coreConfigurations() & QBluetoothDeviceInfo::LowEnergyCoreConfiguration))
        return;
    for (const auto &d : m_devices)
        if (d.address() == info.address()) return;
    m_devices.append(info);
    emit deviceDiscovered(info);
}

void BleManager::onScanFinished() { emit scanFinished(); }

void BleManager::onScanError(QBluetoothDeviceDiscoveryAgent::Error /*error*/)
{
    QString msg = m_agent->errorString();
    if (m_agent->error() == QBluetoothDeviceDiscoveryAgent::UnsupportedDiscoveryMethod) {
        auto s = QBluetoothDeviceDiscoveryAgent::supportedDiscoveryMethods();
        msg += QString(" [supportedMethods=0x%1]").arg(static_cast<int>(s), 0, 16);
    }
    emit errorOccurred(msg);
}

// ---- connection slots -----------------------------------------------------

void BleManager::onControllerConnected()
{
    emit connected(m_controller->remoteAddress().toString());
    m_controller->discoverServices();
}

void BleManager::onControllerDisconnected() { emit disconnected(); }

void BleManager::onControllerError(QLowEnergyController::Error /*error*/)
{
    if (m_controller) emit errorOccurred(m_controller->errorString());
}

void BleManager::onServiceDiscoveryFinished()
{
    if (!m_controller) return;
    const QList<QBluetoothUuid> svcs = m_controller->services();
    emit servicesDiscovered(svcs);

    // Subscribe to every data service available on this device
    for (const auto &uuid : { SVC_CSC, SVC_PWR, SVC_FTMS })
        if (svcs.contains(uuid))
            subscribeService(uuid);
}

// ---- service subscription -------------------------------------------------

void BleManager::subscribeService(const QBluetoothUuid &serviceUuid)
{
    auto *svc = m_controller->createServiceObject(serviceUuid, this);
    if (!svc) return;
    m_services.append(svc);
    connect(svc, &QLowEnergyService::stateChanged,
            this, &BleManager::onServiceStateChanged);
    connect(svc, &QLowEnergyService::characteristicChanged,
            this, &BleManager::onCharacteristicChanged);
    svc->discoverDetails();
}

void BleManager::onServiceStateChanged(QLowEnergyService::ServiceState state)
{
    if (state != QLowEnergyService::RemoteServiceDiscovered) return;
    auto *svc = qobject_cast<QLowEnergyService*>(sender());
    if (!svc) return;

    const QBluetoothUuid u = svc->serviceUuid();
    if      (u == SVC_CSC)  enableNotification(svc, CHR_CSC_MEAS);
    else if (u == SVC_PWR)  enableNotification(svc, CHR_PWR_MEAS);
    else if (u == SVC_FTMS) enableNotification(svc, CHR_FTMS_BIKE);
}

void BleManager::enableNotification(QLowEnergyService *svc,
                                     const QBluetoothUuid &charUuid)
{
    const QLowEnergyCharacteristic c = svc->characteristic(charUuid);
    if (!c.isValid()) return;
    const QLowEnergyDescriptor cccd = c.descriptor(CCCD);
    if (!cccd.isValid()) return;
    svc->writeDescriptor(cccd, QByteArray::fromHex("0100")); // enable notify
}

void BleManager::onCharacteristicChanged(const QLowEnergyCharacteristic &c,
                                          const QByteArray &data)
{
    const QBluetoothUuid u = c.uuid();
    if      (u == CHR_CSC_MEAS)  parseCscMeasurement(data);
    else if (u == CHR_PWR_MEAS)  parsePowerMeasurement(data);
    else if (u == CHR_FTMS_BIKE) parseFtmsIndoorBike(data);
}

// ---- parsers --------------------------------------------------------------

// CSCP spec §4.4 �?CSC Measurement
void BleManager::parseCscMeasurement(const QByteArray &raw)
{
    if (raw.size() < 1) return;
    const auto *p = reinterpret_cast<const quint8*>(raw.constData());
    const quint8 flags = p[0];
    int off = 1;

    // Bit 0: Wheel Revolution Data (UINT32 revs + UINT16 time, 1/1024 s)
    if ((flags & 0x01) && raw.size() >= off + 6) {
        const quint32 revs = qFromLittleEndian<quint32>(p + off); off += 4;
        const quint16 time = qFromLittleEndian<quint16>(p + off); off += 2;
        if (m_cscWheelValid) {
            const quint32 dr = revs - m_cscPrevWheelRevs;
            const quint16 dt = static_cast<quint16>(time - m_cscPrevWheelTime);
            if (dt > 0 && dr > 0)
                emit speedUpdated((dr * WHEEL_CIRCUMFERENCE_M) / (dt / 1024.0) * 3.6);
        }
        m_cscPrevWheelRevs = revs;
        m_cscPrevWheelTime = time;
        m_cscWheelValid    = true;
    }

    // Bit 1: Crank Revolution Data (UINT16 revs + UINT16 time, 1/1024 s)
    if ((flags & 0x02) && raw.size() >= off + 4) {
        const quint16 revs = qFromLittleEndian<quint16>(p + off); off += 2;
        const quint16 time = qFromLittleEndian<quint16>(p + off);
        if (m_cscCrankValid) {
            const quint16 dr = static_cast<quint16>(revs - m_cscPrevCrankRevs);
            const quint16 dt = static_cast<quint16>(time - m_cscPrevCrankTime);
            if (dt > 0) {
                const double rpm = (dr / (dt / 1024.0)) * 60.0;
                if (rpm < 300.0) emit cadenceUpdated(rpm);
            }
        }
        m_cscPrevCrankRevs = revs;
        m_cscPrevCrankTime = time;
        m_cscCrankValid    = true;
    }
}

// Cycling Power Measurement 0x2A63
void BleManager::parsePowerMeasurement(const QByteArray &raw)
{
    if (raw.size() < 4) return;
    const auto *p = reinterpret_cast<const quint8*>(raw.constData());
    const quint16 flags = qFromLittleEndian<quint16>(p);
    const qint16  power = qFromLittleEndian<qint16>(p + 2);
    emit powerUpdated(static_cast<int>(power));

    // Walk optional fields to reach Crank Revolution Data (bit 5)
    int off = 4;
    if (flags & (1 << 0)) off += 1; // Pedal Power Balance
    if (flags & (1 << 2)) off += 2; // Accumulated Torque
    if (flags & (1 << 4)) off += 6; // Wheel Revolution Data (4+2)

    // Bit 5: Crank Revolution Data (UINT16 cumRevs + UINT16 lastEventTime, 1/1024 s)
    if ((flags & (1 << 5)) && raw.size() >= off + 4) {
        const quint16 revs = qFromLittleEndian<quint16>(p + off);
        const quint16 time = qFromLittleEndian<quint16>(p + off + 2);
        if (m_pwrCrankValid) {
            const quint16 dr = static_cast<quint16>(revs - m_pwrPrevCrankRevs);
            const quint16 dt = static_cast<quint16>(time - m_pwrPrevCrankTime);
            if (dt > 0) {
                const double rpm = (dr / (dt / 1024.0)) * 60.0;
                if (rpm < 300.0) emit cadenceUpdated(rpm);
            }
        }
        m_pwrPrevCrankRevs = revs;
        m_pwrPrevCrankTime = time;
        m_pwrCrankValid    = true;
    }
}

// FTMS Indoor Bike Data 0x2AD2
void BleManager::parseFtmsIndoorBike(const QByteArray &raw)
{
    if (raw.size() < 2) return;
    const auto *p = reinterpret_cast<const quint8*>(raw.constData());
    const quint16 flags = qFromLittleEndian<quint16>(p);
    int off = 2;

#define NEED(n) if (raw.size() < off + (n)) return;

    // Bit 0 = 0: Instantaneous Speed present (UINT16, 0.01 km/h)
    if (!(flags & (1 << 0))) {
        NEED(2); emit speedUpdated(qFromLittleEndian<quint16>(p + off) * 0.01); off += 2;
    }
    // Bit 1: Average Speed (UINT16, 0.01 km/h)
    if (flags & (1 << 1)) { NEED(2); off += 2; }
    // Bit 2: Instantaneous Cadence (UINT16, 0.5 rpm)
    if (flags & (1 << 2)) {
        NEED(2); emit cadenceUpdated(qFromLittleEndian<quint16>(p + off) * 0.5); off += 2;
    }
    // Bit 3: Average Cadence (UINT16, 0.5 rpm)
    if (flags & (1 << 3)) { NEED(2); off += 2; }
    // Bit 4: Total Distance (UINT24, 1 m)
    if (flags & (1 << 4)) {
        NEED(3);
        const quint32 dist = p[off] | (quint32(p[off+1])<<8) | (quint32(p[off+2])<<16);
        emit distanceUpdated(static_cast<int>(dist));
        off += 3;
    }
    // Bit 5: Resistance Level (SINT16)
    if (flags & (1 << 5)) {
        NEED(2); emit resistanceUpdated(qFromLittleEndian<qint16>(p + off)); off += 2;
    }
    // Bit 6: Instantaneous Power (SINT16, 1 W)
    if (flags & (1 << 6)) {
        NEED(2); emit powerUpdated(static_cast<int>(qFromLittleEndian<qint16>(p + off))); off += 2;
    }
    // Bit 7: Average Power (SINT16, 1 W)
    if (flags & (1 << 7)) { NEED(2); off += 2; }
    // Bit 8: Expended Energy (UINT16 total + UINT16/h + UINT8/min = 5 bytes)
    if (flags & (1 << 8)) { NEED(5); off += 5; }
    // Bit 9: Heart Rate (UINT8, bpm)
    if (flags & (1 << 9)) {
        NEED(1); emit heartRateUpdated(static_cast<int>(p[off])); off += 1;
    }
    // Bit 10: Metabolic Equivalent (UINT8, 0.1)
    if (flags & (1 << 10)) { NEED(1); off += 1; }
    // Bit 11: Elapsed Time (UINT16, 1 s)
    if (flags & (1 << 11)) {
        NEED(2); emit elapsedTimeUpdated(static_cast<int>(qFromLittleEndian<quint16>(p + off))); off += 2;
    }
    // Bit 12: Remaining Time (UINT16, 1 s)
    if (flags & (1 << 12)) { NEED(2); off += 2; }

#undef NEED
}

