#include "rtsp-setup-url.h"

#include <gst/gst.h>
#include <gst/rtsp/gstrtspmessage.h>

QByteArray correctedSetupUrl(const QByteArray& location, const QByteArray& requestUrl) {
    const int locationSlash = location.lastIndexOf('/');
    const int requestSlash = requestUrl.lastIndexOf('/');
    // Dấu hiệu của lỗi: yêu cầu nằm ngang hàng với location thay vì nằm dưới nó.
    const bool sibling = locationSlash >= 0 && !location.endsWith('/') && requestUrl != location &&
                         requestUrl.left(requestSlash) == location.left(locationSlash);
    return sibling ? location + requestUrl.mid(requestSlash) : requestUrl;
}

namespace {

gboolean beforeSend(GstElement*, GstRTSPMessage* message, gpointer location) {
    if (message->type == GST_RTSP_MESSAGE_REQUEST && message->type_data.request.method == GST_RTSP_SETUP) {
        const QByteArray fixed =
            correctedSetupUrl(static_cast<const char*>(location), message->type_data.request.uri);
        g_free(message->type_data.request.uri);
        message->type_data.request.uri = g_strdup(fixed.constData());
    }
    return TRUE;  // FALSE sẽ khiến rtspsrc bỏ không gửi yêu cầu
}

void freeLocation(gpointer location, GClosure*) {
    g_free(location);
}

}  // namespace

void installRtspSetupFix(GstElement* source, const QByteArray& location) {
    if (g_signal_lookup("before-send", G_OBJECT_TYPE(source)) == 0) {
        return;
    }
    g_signal_connect_data(source, "before-send", G_CALLBACK(beforeSend), g_strdup(location.constData()),
                          freeLocation, static_cast<GConnectFlags>(0));
}
