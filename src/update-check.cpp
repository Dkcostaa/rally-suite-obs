#include "update-check.hpp"
#include "version.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace {

const char *kLatestApi = "https://api.github.com/repos/Dkcostaa/rally-suite-obs/releases/latest";
const char *kReleasesPage = "https://github.com/Dkcostaa/rally-suite-obs/releases/latest";
constexpr int kFirstCheckMs = 30 * 1000;      // after OBS has finished starting
constexpr int kEveryMs = 24 * 60 * 60 * 1000; // once a day
constexpr qint64 kMaxBytes = 256 * 1024;      // a release record is a few KB; refuse anything bigger

} // namespace

UpdateCheck::UpdateCheck(QObject *parent, Found found) : QObject(parent), found_(std::move(found))
{
	net_ = new QNetworkAccessManager(this);
	timer_ = new QTimer(this);
	timer_->setInterval(kEveryMs);
	connect(timer_, &QTimer::timeout, this, [this]() { check(); });
	QTimer::singleShot(kFirstCheckMs, this, [this]() {
		check();
		timer_->start();
	});
}

const char *UpdateCheck::releasesPage()
{
	return kReleasesPage;
}

void UpdateCheck::setEnabled(bool on)
{
	enabled_ = on;
}

void UpdateCheck::check()
{
	if (!enabled_ || busy_)
		return;
	busy_ = true;

	QNetworkRequest request{QUrl(QString::fromLatin1(kLatestApi))};
	request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("rally-suite/" RALLY_SUITE_VERSION));
	request.setRawHeader("Accept", "application/vnd.github+json");
	request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
	request.setTransferTimeout(15000);
	// TLS certificates are checked by Qt as normal; errors are never ignored.

	QNetworkReply *reply = net_->get(request);
	connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
		if (received > kMaxBytes)
			reply->abort();
	});
	connect(reply, &QNetworkReply::finished, this, [this, reply]() {
		busy_ = false;
		reply->deleteLater();
		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if (reply->error() != QNetworkReply::NoError || status != 200)
			return; // offline, rate-limited or no release yet: try again tomorrow, silently
		const QByteArray body = reply->read(kMaxBytes);
		const QJsonDocument doc = QJsonDocument::fromJson(body);
		if (!doc.isObject())
			return;
		const QJsonObject release = doc.object();
		if (release.value(QStringLiteral("draft")).toBool() ||
		    release.value(QStringLiteral("prerelease")).toBool())
			return;
		const std::string tag = release.value(QStringLiteral("tag_name")).toString().toStdString();
		if (rally::isNewerVersion(tag, RALLY_SUITE_VERSION) && found_)
			found_(QString::fromStdString(tag));
	});
}
