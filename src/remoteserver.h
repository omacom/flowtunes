#pragma once

#include <QNetworkAccessManager>
#include <QObject>

#include "musicconnection.h"

// An explicitly selected music server, independent of a local model engine.
// Settings contain a key file's path, never the bearer token itself.
class RemoteServer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString endpoint READ endpoint NOTIFY changed)
    Q_PROPERTY(QString keyFile READ keyFile NOTIFY changed)
    Q_PROPERTY(bool vocals READ vocals NOTIFY changed)
    Q_PROPERTY(QString api READ api NOTIFY changed)
    Q_PROPERTY(QString modelId READ modelId NOTIFY changed)
    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
    Q_PROPERTY(bool testing READ testing NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)

public:
    explicit RemoteServer(QObject *parent = nullptr);
    QString endpoint() const { return m_endpoint; }
    QString keyFile() const { return m_keyFile; }
    bool vocals() const { return m_vocals; }
    QString api() const { return m_api; }
    QString modelId() const { return m_modelId; }
    bool enabled() const { return m_enabled; }
    bool testing() const { return m_testing; }
    QString message() const { return m_message; }
    MusicConnection connection() const;

    // Validate and save before using. A failed edit leaves the current server intact.
    Q_INVOKABLE bool configure(const QString &endpoint, const QString &keyFile, bool vocals);
    Q_INVOKABLE bool configureAudioCpp(const QString &endpoint, const QString &keyFile, const QString &modelId);
    Q_INVOKABLE void useLocal();
    Q_INVOKABLE void test();

signals:
    void changed();
    void selectionChanged();

private:
    bool save(const QString &endpoint, const QString &keyFile, bool vocals, const QString &api, const QString &modelId);
    QString m_endpoint;
    QString m_keyFile;
    QString m_api;
    QString m_modelId;
    bool m_vocals = true;
    bool m_enabled = false;
    bool m_testing = false;
    QString m_message;
    int m_revision = 0;
    QNetworkAccessManager m_network;
};
