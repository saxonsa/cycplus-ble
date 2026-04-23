# BleManager Integration Guide

`BleManager` 是一个基于 **Qt 6 Bluetooth (BLE)** 的单文件库，用于连接室内骑行台（如 Cycplus T2），
实时接收功率、踏频、速度、心率、距离、已用时间、阻力等数据。

---

## 依赖

| 条目 | 要求 |
|---|---|
| Qt | 6.x，模块：`core bluetooth`（不需要 `gui` / `widgets`） |
| 编译器 | MSVC 2022 x64（Windows，需 WinRT 蓝牙后端） |
| 操作系统 | Windows 10/11，系统蓝牙服务已启用 |
| 文件 | `src/BleManager.h` + `src/BleManager.cpp`（两个文件，无其他依赖） |

---

## 接入步骤

### 1. 复制文件

把以下两个文件复制到你的项目里：

```
src/BleManager.h
src/BleManager.cpp
```

### 2. 修改 `.pro` 文件

```pro
QT += core bluetooth
CONFIG += c++17

SOURCES += main.cpp BleManager.cpp
HEADERS += BleManager.h
```

### 3. 最小示例

```cpp
#include <QCoreApplication>
#include <QDebug>
#include "BleManager.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    BleManager ble;

    // ---- 扫描到设备后自动连接目标 ----
    QObject::connect(&ble, &BleManager::deviceDiscovered,
                     [&](const QBluetoothDeviceInfo &info) {
        qDebug() << "Found:" << info.name() << info.address().toString();
        if (info.name().contains("T2")) {   // 按名称过滤
            ble.stopScan();
            ble.connectToDevice(info);
        }
    });

    // ---- 连接成功 ----
    QObject::connect(&ble, &BleManager::connected,
                     [](const QString &addr) {
        qDebug() << "Connected to" << addr;
    });

    // ---- 实时数据 ----
    QObject::connect(&ble, &BleManager::powerUpdated,
                     [](int watts) { qDebug() << "Power:" << watts << "W"; });

    QObject::connect(&ble, &BleManager::cadenceUpdated,
                     [](double rpm) { qDebug() << "Cadence:" << rpm << "rpm"; });

    QObject::connect(&ble, &BleManager::speedUpdated,
                     [](double kmh) { qDebug() << "Speed:" << kmh << "km/h"; });

    QObject::connect(&ble, &BleManager::heartRateUpdated,
                     [](int bpm) { qDebug() << "HR:" << bpm << "bpm"; });

    QObject::connect(&ble, &BleManager::distanceUpdated,
                     [](int m) { qDebug() << "Distance:" << m << "m"; });

    QObject::connect(&ble, &BleManager::elapsedTimeUpdated,
                     [](int s) { qDebug() << "Elapsed:" << s << "s"; });

    QObject::connect(&ble, &BleManager::resistanceUpdated,
                     [](int level) { qDebug() << "Resistance:" << level; });

    // ---- 错误处理 ----
    QObject::connect(&ble, &BleManager::errorOccurred,
                     [](const QString &msg) { qWarning() << "Error:" << msg; });

    // ---- 断开连接 ----
    QObject::connect(&ble, &BleManager::disconnected,
                     []() { qDebug() << "Disconnected"; });

    // ---- 开始扫描（默认 10 秒超时）----
    ble.startScan();

    return app.exec();
}
```

---

## 完整 API

### 公开方法

```cpp
// 开始 BLE 扫描，timeoutMs 后自动停止（默认 10000 ms）
void startScan(int timeoutMs = 10000);

// 提前停止扫描
void stopScan();

// 连接到指定设备（通常在 deviceDiscovered 信号里调用）
void connectToDevice(const QBluetoothDeviceInfo &info);

// 主动断开连接
void disconnectDevice();

// 返回本次扫描发现的所有 BLE 设备列表
const QList<QBluetoothDeviceInfo> &devices() const;
```

### 信号（Signals）

#### 扫描 / 连接状态

| 信号 | 参数 | 触发时机 |
|---|---|---|
| `scanStarted()` | — | `startScan()` 成功启动 |
| `scanFinished()` | — | 扫描超时或 `stopScan()` 后 |
| `deviceDiscovered(info)` | `QBluetoothDeviceInfo` | 每发现一个 BLE 设备 |
| `connecting(id)` | `QString` 地址 | 正在发起连接 |
| `connected(id)` | `QString` 地址 | 已连接，服务发现开始 |
| `disconnected()` | — | 连接断开（主动或被动） |
| `servicesDiscovered(list)` | `QList<QBluetoothUuid>` | 服务列表枚举完成 |
| `errorOccurred(msg)` | `QString` | 任意错误 |

#### 实时训练数据

| 信号 | 参数类型 | 单位 | 数据来源 |
|---|---|---|---|
| `powerUpdated(watts)` | `int` | W | Cycling Power 0x1818 或 FTMS 0x1826 |
| `cadenceUpdated(rpm)` | `double` | rpm | CSC 0x1816 / Cycling Power 0x1818 / FTMS 0x1826 |
| `speedUpdated(kmh)` | `double` | km/h | CSC 0x1816 或 FTMS 0x1826 |
| `heartRateUpdated(bpm)` | `int` | bpm | FTMS 0x1826（设备有心率表时） |
| `distanceUpdated(meters)` | `int` | m | FTMS 0x1826 |
| `elapsedTimeUpdated(seconds)` | `int` | s | FTMS 0x1826 |
| `resistanceUpdated(level)` | `int` | 无量纲 | FTMS 0x1826 |

> **注意**：设备并非支持所有字段。只订阅到数据时才会 emit，没有数据的信号不会触发。

---

## 自动订阅逻辑

连接成功后，`BleManager` 自动发现并订阅以下三个服务（若设备提供）：

| GATT UUID | 名称 | 特征值 |
|---|---|---|
| `0x1816` | Cycling Speed & Cadence | `0x2A5B` CSC Measurement |
| `0x1818` | Cycling Power | `0x2A63` Power Measurement |
| `0x1826` | Fitness Machine (FTMS) | `0x2AD2` Indoor Bike Data |

无需手动操作，连接后数据会自动流入。

---

## 数据来源优先级说明

同一字段可能来自多个服务，设备会按自身支持情况发送：

- **速度**：FTMS Indoor Bike Data 优先；CSC Wheel Revolution 作为补充
- **踏频**：FTMS Indoor Bike Data / Cycling Power 任一先到
- **功率**：Cycling Power Measurement 与 FTMS 均会 emit，以最后收到的为准

如果你只需要功率，只连 Cycling Power 服务即可（目前 `BleManager` 默认全部订阅）。

---

## 已验证设备

| 设备 | BLE 地址 | 支持服务 |
|---|---|---|
| Cycplus T2 12423 | `C4:7A:CA:29:7B:2D` | 0x1816 / 0x1818 / 0x1826 |

---

## 常见问题

**Q: 扫描不到设备？**  
A: 确认 Windows 蓝牙已开启，且 "Bluetooth Support Service" 服务运行中。程序需以普通用户权限运行（不要以 Administrator 身份运行，否则 WinRT 蓝牙权限异常）。

**Q: 连接后没有数据？**  
A: 先用 `servicesDiscovered` 信号打印设备提供的服务列表，确认设备有 0x1816 / 0x1818 / 0x1826 中的至少一个。

**Q: 能在 Linux / macOS 上用吗？**  
A: `BleManager` 使用标准 Qt Bluetooth API，理论上跨平台，但目前只在 Windows MSVC + WinRT 后端测试过。

**Q: 如何按 MAC 地址直连，跳过扫描？**  
```cpp
// Windows WinRT 后端支持直接构造 QBluetoothDeviceInfo
QBluetoothAddress addr("C4:7A:CA:29:7B:2D");
QBluetoothDeviceInfo info(addr, "T2 12423", 0);
ble.connectToDevice(info);
```
