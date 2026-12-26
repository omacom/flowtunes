#include "remoteserver.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>

namespace {

QByteArray readKey(const QString &path) {
    QFile file(path);
    // Bound the read and reject header control characters, including newlines.
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly) || file.size() > 4096)
        return {};
    const QByteArray key = file.readAll().trimmed();
    for (char c : key)
        if (static_cast<unsigned char>(c) < 33 || static_cast<unsigned char>(c) > 126)
            return {};
    return key;
}

} // namespace

RemoteServer::RemoteServer(QObject *parent) : QObject(parent) {
    const QSettings settings;
    m_endpoint = MusicConnection::normalizedOrigin(settings.value("remote/endpoint").toString());
    m_keyFile = settings.value("remote/keyFile").toString();
    m_vocals = settings.value("remote/vocals", true).toBool();
    m_api = settings.value("remote/api", m_vocals ? "acestep" : "sa3").toString();
    m_modelId = settings.value("remote/modelId").toString();
    m_enabled = settings.value("remote/enabled", false).toBool() && !m_endpoint.isEmpty();
}

MusicConnection RemoteServer::connection() const { return {m_endpoint, readKey(m_keyFile)}; }

bool RemoteServer::configure(const QString &endpoint, const QString &keyFile, bool vocals) {
    return save(endpoint, keyFile, vocals, vocals ? "acestep" : "sa3", {});
}

bool RemoteServer::configureAudioCpp(const QString &endpoint, const QString &keyFile, const QString &modelId) {
    static const QRegularExpression validId("^[A-Za-z0-9][A-Za-z0-9._:/-]{0,255}$");
    if (!validId.match(modelId.trimmed()).hasMatch()) {
        m_message = tr("Enter the ACE-Step model ID configured on the audio.cpp server.");
        emit changed();
        return false;
    }
    return save(endpoint, keyFile, true, "audiocpp", modelId.trimmed());
}

bool RemoteServer::save(const QString &endpoint, const QString &keyFile, bool vocals, const QString &api, const QString &modelId) {
    const QString origin = MusicConnection::normalizedOrigin(endpoint);
    QString path = keyFile.trimmed();
    if (path.startsWith("~/"))
        path = QDir::homePath() + path.mid(1);
    if (origin.isEmpty()) {
        m_message = tr("Enter an HTTP or HTTPS music server URL without credentials, a query or a fragment.");
        emit changed();
        return false;
    }
    if (!path.isEmpty() && (!QFileInfo(path).isAbsolute() || readKey(path).isEmpty())) {
        m_message = tr("Choose a readable key file with a bearer token, or leave it empty for a server without authentication.");
        emit changed();
        return false;
    }
    ++m_revision;
    m_endpoint = origin;
    m_keyFile = path;
    m_vocals = vocals;
    m_api = api;
    m_modelId = modelId;
    m_enabled = true;
    m_testing = false;
    m_message.clear();
    QSettings settings;
    // Keep the entered base for loading: strip its optional /v1 exactly once.
    settings.setValue("remote/endpoint", endpoint.trimmed());
    settings.setValue("remote/keyFile", m_keyFile);
    settings.setValue("remote/vocals", m_vocals);
    settings.setValue("remote/api", m_api);
    settings.setValue("remote/modelId", m_modelId);
    settings.setValue("remote/enabled", true);
    emit selectionChanged();
    emit changed();
    return true;
}

void RemoteServer::useLocal() {
    if (!m_enabled)
        return;
    ++m_revision;
    m_enabled = false;
    m_testing = false;
    m_message.clear();
    QSettings().setValue("remote/enabled", false);
    emit selectionChanged();
    emit changed();
}

void RemoteServer::test() {
    if (!m_enabled || m_testing)
        return;
    const MusicConnection server = connection();
    if (!m_keyFile.isEmpty() && server.key.isEmpty()) {
        m_message = tr("The music server key file is empty or unreadable.");
        emit changed();
        return;
    }
    m_testing = true;
    m_message.clear();
    QNetworkRequest request = server.request(m_api == "audiocpp" ? "/v1/models" : "/props");
    request.setTransferTimeout(10000);
    QNetworkReply *reply = m_network.get(request);
    QTimer::singleShot(10000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::readyRead, reply, [reply] {
        if (reply->bytesAvailable() > 1024 * 1024)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, revision = m_revision, vocals = m_vocals, api = m_api, modelId = m_modelId] {
        reply->deleteLater();
        if (revision != m_revision)
            return;
        m_testing = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401 || status == 403) {
            m_message = tr("The music server rejected the key. Check its key file and gateway permissions.");
        } else if (status >= 300 && status < 400) {
            m_message = tr("The music server redirected the request. Enter its final URL.");
        } else if (reply->error() != QNetworkReply::NoError) {
            m_message = tr("The music server couldn't be reached: %1").arg(reply->errorString());
        } else if (api == "audiocpp") {
            const QJsonArray models = QJsonDocument::fromJson(reply->readAll()).object().value("data").toArray();
            bool registered = false;
            for (const QJsonValue &value : models) {
                const QJsonObject model = value.toObject();
                registered = registered || (model.value("id").toString() == modelId && model.value("family").toString() == "ace_step"
                                             && model.value("task").toString() == "gen" && model.value("mode").toString() == "offline");
            }
            m_message = registered ? tr("Connected. The ACE-Step model is registered; play a genre to verify generation.")
                                   : tr("The server didn't list that ID as an offline ACE-Step generation model.");
        } else {
            const QJsonObject models = QJsonDocument::fromJson(reply->readAll()).object().value("models").toObject();
            const QStringList parts = vocals ? QStringList{"lm", "embedding", "dit", "vae"}
                                             : QStringList{"dit", "decoder", "text_encoder", "tokenizer"};
            bool ready = true;
            for (const QString &part : parts)
                ready = ready && !models.value(part).toArray().isEmpty();
            m_message = ready ? tr("Connected. The server has the models needed to make music.")
                              : tr("The server didn't report the required music models. Check the server type and model setup.");
        }
        emit changed();
    });
    emit changed();
}
