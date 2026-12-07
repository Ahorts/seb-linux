#include "network_resource_loader.h"

#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace seb::configuration::data_resources {

NetworkResourceLoader::NetworkResourceLoader(const contracts::AppConfig &appConfig)
    : appConfig_(appConfig)
{
}

bool NetworkResourceLoader::canLoad(const QUrl &resource) const
{
    return resource.scheme().startsWith(QStringLiteral("http")) ||
           resource.scheme() == appConfig_.sebUriScheme ||
           resource.scheme() == appConfig_.sebUriSchemeSecure;
}

contracts::LoadStatus NetworkResourceLoader::tryLoad(const QUrl &resource, QByteArray &data) const
{
    // Like the official clients, fetch seb:// and sebs:// links over http(s).
    QUrl url = resource;
    if (url.scheme() == appConfig_.sebUriSchemeSecure) url.setScheme(QStringLiteral("https"));
    else if (url.scheme() == appConfig_.sebUriScheme) url.setScheme(QStringLiteral("http"));

    QNetworkAccessManager manager;
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    auto *reply = manager.get(request);
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (reply->error() != QNetworkReply::NoError) {
        reply->deleteLater();
        return contracts::LoadStatus::LoadWithBrowser;
    }

    const QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
    data = reply->readAll();
    reply->deleteLater();

    const QByteArray trimmed = data.trimmed().left(512).toLower();
    if (contentType.startsWith(QStringLiteral("text/html"), Qt::CaseInsensitive) ||
        trimmed.startsWith("<!doctype html") || trimmed.startsWith("<html")) {
        return contracts::LoadStatus::LoadWithBrowser;
    }

    return contracts::LoadStatus::Success;
}

}  // namespace seb::configuration::data_resources
