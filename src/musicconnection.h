#pragma once

#include <QNetworkRequest>
#include <QString>
#include <QUrl>

// Copied when a job starts, so even its late cancellation goes to the
// server that accepted it, with that server's credentials.
struct MusicConnection {
    QString origin;
    QByteArray key;

    QNetworkRequest request(const QString &path) const {
        QNetworkRequest request(QUrl(origin + path));
        if (!key.isEmpty())
            request.setRawHeader("Authorization", "Bearer " + key);
        request.setTransferTimeout(30000);
        // A gateway must route internally; never forward a bearer token to
        // a redirect target, including another path on the same host.
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        return request;
    }

    static QString normalizedOrigin(const QString &address) {
        QUrl url(address.trimmed(), QUrl::StrictMode);
        if (!url.isValid() || (url.scheme() != "http" && url.scheme() != "https") || url.host().isEmpty()
            || !url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment() || url.port() == 0)
            return {};
        QString path = url.path();
        while (path.endsWith('/'))
            path.chop(1);
        if (path.endsWith("/v1"))
            path.chop(3);
        url.setPath(path);
        return url.toString(QUrl::FullyEncoded);
    }
};
