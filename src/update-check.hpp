// Once-a-day "Update available" check (Danny approved, 2026-11-29).
// The plugin's ONLY network call: one read-only request to GitHub's public "latest release" page for this repo.
// It sends nothing about the streamer, never downloads or installs anything, and the "Get it" button always
// opens the fixed official Releases page, never a link from the response. Can be turned off in the dock.
#pragma once

#include <QObject>
#include <QString>

#include <functional>

class QNetworkAccessManager;
class QTimer;

class UpdateCheck : public QObject {
public:
	using Found = std::function<void(const QString &version)>;
	UpdateCheck(QObject *parent, Found found);
	void setEnabled(bool on);
	static const char *releasesPage();

private:
	void check();
	QNetworkAccessManager *net_ = nullptr;
	QTimer *timer_ = nullptr;
	Found found_;
	bool enabled_ = true;
	bool busy_ = false;
};
