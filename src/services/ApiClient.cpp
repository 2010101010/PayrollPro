#include "ApiClient.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslError>
#include <QTimer>
#include <QUrl>

namespace pp {

namespace {
ApiConfig g_cfg;

struct Reply {
    bool networkOk = false;
    int status = 0;
    QJsonObject json;
    QString error;
};

Reply request(const QString& path, const QByteArray* body, int timeoutMs) {
    Reply out;
    QNetworkAccessManager nam;
    QNetworkRequest req(QUrl(g_cfg.baseUrl + path));
    req.setRawHeader("X-Scanner-Key", g_cfg.key().toUtf8());
    req.setRawHeader("Accept", "application/json");
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("PayrollPro-Desktop"));
    if (body) req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));

    QNetworkReply* reply = body ? nam.post(req, *body) : nam.get(req);
    if (g_cfg.ignoreSslErrors)
        QObject::connect(reply, &QNetworkReply::sslErrors, reply, [reply](const QList<QSslError>&) { reply->ignoreSslErrors(); });

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(timeoutMs);
    loop.exec();

    if (!reply->isFinished()) {
        reply->abort();
        reply->deleteLater();
        out.error = QStringLiteral("Server API tidak merespons (timeout).");
        return out;
    }
    out.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = reply->readAll();
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isObject()) out.json = doc.object();
    if (out.status == 0) {
        out.error = QStringLiteral("Tidak dapat terhubung ke server API. Periksa alamat, jaringan, dan sertifikat HTTPS.");
    } else {
        out.networkOk = true;
    }
    reply->deleteLater();
    return out;
}
} // namespace

void ApiClient::configure(const ApiConfig& cfg) { g_cfg = cfg; }
bool ApiClient::enabled() { return g_cfg.enabled; }

Result ApiClient::scan(const QString& token, QString* message, const QString& dailyToken) {
    QJsonObject o{{QStringLiteral("token"), token}, {QStringLiteral("device"), QStringLiteral("PayrollPro Desktop")}, {QStringLiteral("source"), QStringLiteral("QR_DESKTOP")}};
    if (!dailyToken.isEmpty()) o.insert(QStringLiteral("dailyToken"), dailyToken);
    const QByteArray body = QJsonDocument(o).toJson(QJsonDocument::Compact);
    const Reply r = request(QStringLiteral("/api/attendance/scan"), &body, g_cfg.timeoutMs);
    if (!r.networkOk) return Result::fail(QStringLiteral("API_OFFLINE"), r.error);
    const QString msg = r.json.value(QStringLiteral("message")).toString();
    if (r.status == 200 && r.json.value(QStringLiteral("ok")).toBool()) {
        if (message) *message = msg;
        return Result::success(msg);
    }
    if (r.status == 401) return Result::fail(QStringLiteral("API_AUTH"), QStringLiteral("Kunci scanner ditolak oleh server API."));
    return Result::fail(QStringLiteral("SCAN"), msg.isEmpty() ? QStringLiteral("Absensi gagal (kode %1).").arg(r.status) : msg);
}

QList<QVariantMap> ApiClient::today(Result* st) {
    // Timeout pendek: dipanggil berkala dari UI.
    const Reply r = request(QStringLiteral("/api/attendance/today"), nullptr, 2000);
    if (!r.networkOk || r.status != 200) {
        if (st) *st = Result::fail(QStringLiteral("API_OFFLINE"), r.error);
        return {};
    }
    QList<QVariantMap> list;
    const QJsonArray items = r.json.value(QStringLiteral("items")).toArray();
    for (const QJsonValue& v : items) list.append(v.toObject().toVariantMap());
    if (st) *st = Result::success();
    return list;
}

} // namespace pp
