#include "EventBus.h"

namespace Obsbot {

EventBus &EventBus::instance() {
    static EventBus s_bus;
    return s_bus;
}

EventBus::EventBus(QObject *parent) : QObject(parent) {
    qRegisterMetaType<Obsbot::ConnectionState>("Obsbot::ConnectionState");
    qRegisterMetaType<Obsbot::DeviceIdentity>("Obsbot::DeviceIdentity");
    qRegisterMetaType<Obsbot::DeviceTelemetry>("Obsbot::DeviceTelemetry");
    qRegisterMetaType<Obsbot::ControlKey>("Obsbot::ControlKey");
    qRegisterMetaType<Obsbot::ReconcileSnapshot>("Obsbot::ReconcileSnapshot");
    qRegisterMetaType<Obsbot::CommandResultEvent>("Obsbot::CommandResultEvent");
    qRegisterMetaType<Obsbot::LogEvent>("Obsbot::LogEvent");
}

} // namespace Obsbot
