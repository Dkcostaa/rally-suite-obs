// The "Rally Suite" dock inside OBS (design B with C's tiles, 2026-11-29):
// Rally header, tabs (Multistream, Docks, Scenes soon), platform tiles with one switch each.
#pragma once

#include <QWidget>

#include <map>
#include <string>

class QAbstractButton;
class QGridLayout;
class QLabel;
class QStackedWidget;
class QPushButton;
class QTimer;
class UpdateCheck;
struct RallyTarget;

class RallyDock : public QWidget {
public:
	explicit RallyDock(QWidget *parent = nullptr);
	void refresh();
	void notice(const QString &text);

private:
	QWidget *buildMultistream();
	QWidget *buildDocks();
	void showTab(int index);
	void tick();
	void edit(const RallyTarget *existing);

	QStackedWidget *pages_ = nullptr;
	QPushButton *tabs_[3] = {nullptr, nullptr, nullptr};
	QLabel *account_ = nullptr;
	QLabel *timer_ = nullptr;
	QLabel *liveCount_ = nullptr;
	QLabel *banner_ = nullptr;
	QLabel *notice_ = nullptr;
	QWidget *update_ = nullptr; // "Rally Suite X is out" bar
	QLabel *updateText_ = nullptr;
	QString updateVersion_;
	UpdateCheck *updates_ = nullptr;
	QGridLayout *tiles_ = nullptr;
	QAbstractButton *autoStart_ = nullptr;
	QTimer *clock_ = nullptr;
	struct Meta {
		QLabel *label;
		QString suffix;
	};
	std::map<std::string, Meta> meta_; // per-destination bitrate/uptime line, updated every second
	QLabel *mainMeta_ = nullptr;
	unsigned long long mainBytes_ = 0;
	unsigned long long mainSample_ = 0;
};
