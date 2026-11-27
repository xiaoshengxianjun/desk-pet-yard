#include "yard.h"
#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <windows.h>
#include <wtsapi32.h>

class SessionFilter final : public QObject, public QAbstractNativeEventFilter {
  public:
    explicit SessionFilter(Yard &yard)
        : m_yard(yard), m_hwnd(reinterpret_cast<HWND>(yard.pet().winId())) {
        WTSRegisterSessionNotification(m_hwnd, NOTIFY_FOR_THIS_SESSION);
        qApp->installNativeEventFilter(this);
    }
    ~SessionFilter() override {
        qApp->removeNativeEventFilter(this);
        WTSUnRegisterSessionNotification(m_hwnd);
    }
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *) override {
        auto *msg = static_cast<MSG *>(message);
        if (msg->hwnd != m_hwnd)
            return false;
        if (msg->message == WM_WTSSESSION_CHANGE) {
            if (msg->wParam == WTS_SESSION_LOCK)
                m_yard.setSuspended(true, Yard::PauseSource::Session);
            if (msg->wParam == WTS_SESSION_UNLOCK)
                m_yard.setSuspended(false, Yard::PauseSource::Session);
        } else if (msg->message == WM_POWERBROADCAST) {
            if (msg->wParam == PBT_APMSUSPEND)
                m_yard.setSuspended(true);
            if (msg->wParam == PBT_APMRESUMEAUTOMATIC)
                m_yard.setSuspended(false);
        }
        return false;
    }

  private:
    Yard &m_yard;
    HWND m_hwnd;
};
std::unique_ptr<QObject> observeSession(Yard &yard) { return std::make_unique<SessionFilter>(yard); }
