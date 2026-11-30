#include "rally-dock.hpp"
#include "multistream.hpp"
#include "update-check.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <util/platform.h>

#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace {

const char *kRallySuiteUrl = "https://costachat.gg/creator-hub?section=obs-docks";

// Rally tokens (Tide): Deep Navy, Panel, Raised, Line, Frost, muted, teal.
const char *kStyle = R"(
#rallyDock, #rallyDock QDialog { background: #0B1220; }
#rallyDock QLabel { color: #F5F8FC; background: transparent; }
#rallyDock QLabel[muted="true"] { color: #9AA8BF; }
#rallyDock QLabel#eyebrow { color: #9AA8BF; font-size: 11px; font-weight: 600; letter-spacing: 1px; }
#rallyDock QLabel#pill { border: 1px solid #263452; border-radius: 11px; padding: 2px 9px; font-size: 12px; font-weight: 700; }
#rallyDock QWidget#update { background: #10283A; border: 1px solid #1C5A5A; border-radius: 8px; }
#rallyDock QLabel#banner { background: #2A2113; border: 1px solid #6B4E1A; border-radius: 8px; padding: 8px 10px; }
#rallyDock QFrame#tile { background: #121B2E; border: 1px solid #263452; border-radius: 12px; }
#rallyDock QFrame#tile[state="failed"] { border-color: #6B2A2A; }
#rallyDock QFrame#tile[state="retry"] { border-color: #6B4E1A; }
#rallyDock QFrame#card { background: #121B2E; border: 1px solid #263452; border-radius: 12px; }
#rallyDock QWidget#tabBar { border-bottom: 1px solid #263452; }
#rallyDock QPushButton { background: #1A2540; color: #F5F8FC; border: 1px solid #263452; border-radius: 8px; padding: 6px 12px; font-weight: 600; min-height: 22px; }
#rallyDock QPushButton:hover { background: #22304F; }
#rallyDock QPushButton:focus { border-color: #2DD4BF; }
#rallyDock QPushButton#primary { border: 0; color: #0B1220; background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #2DD4BF, stop:1 #60A5FA); }
#rallyDock QPushButton#link { background: transparent; border: 0; color: #2DD4BF; padding: 4px 2px; }
#rallyDock QPushButton#tab { background: transparent; border: 0; border-bottom: 2px solid transparent; border-radius: 0; color: #9AA8BF; padding: 8px 10px; }
#rallyDock QPushButton#tab:checked { color: #F5F8FC; border-bottom-color: #14B8A6; }
#rallyDock QPushButton#tab:disabled { color: #6B7A94; }
#rallyDock QPushButton#addTile { border: 1px dashed #33456B; background: transparent; color: #9AA8BF; border-radius: 12px; min-height: 96px; }
#rallyDock QPushButton#addTile:hover { color: #F5F8FC; border-color: #2DD4BF; }
#rallyDock QScrollArea, #rallyDock QScrollArea > QWidget > QWidget { background: transparent; border: 0; }
#rallyDock QLineEdit, #rallyDock QSpinBox, #rallyDock QComboBox { background: #0B1220; color: #F5F8FC; border: 1px solid #263452; border-radius: 8px; padding: 6px 8px; }
#rallyDock QCheckBox { color: #C9D3E3; }
#rallyDock QLabel#title { font-size: 16px; font-weight: 700; }
#rallyDock QLabel#tileName { font-size: 14px; font-weight: 700; }
#rallyDock QLabel#timer { font-family: "JetBrains Mono", "DejaVu Sans Mono", monospace; font-size: 24px; font-weight: 700; }
#rallyDock QLabel#mono { font-family: "JetBrains Mono", "DejaVu Sans Mono", monospace; font-size: 12px; color: #9AA8BF; }
#rallyDock QLabel#cardTitle { font-size: 15px; font-weight: 700; }
#rallyDock QLabel#rowName { font-weight: 700; }
)";

struct Platform {
	QString label;
	QColor color;
};

Platform platformOf(const std::string &server, const std::string &name)
{
	const QString s = QString::fromStdString(server + " " + name).toLower();
	if (s.contains("twitch"))
		return {"Twitch", QColor("#9146FF")};
	if (s.contains("youtube"))
		return {"YouTube", QColor("#FF0000")};
	if (s.contains("kick"))
		return {"Kick", QColor("#53FC18")};
	if (s.contains("tiktok"))
		return {"TikTok", QColor("#FE2C55")};
	if (s.contains("facebook"))
		return {"Facebook", QColor("#1877F2")};
	return {"Custom", QColor("#9AA8BF")};
}

QString clock(long long secs)
{
	return QStringLiteral("%1:%2:%3")
		.arg(secs / 3600)
		.arg((secs / 60) % 60, 2, 10, QLatin1Char('0'))
		.arg(secs % 60, 2, 10, QLatin1Char('0'));
}

QString mbps(int kbps)
{
	return QString::number(kbps / 1000.0, 'f', 1) + QStringLiteral(" Mbps");
}

bool running(TargetState s)
{
	return s == TargetState::Starting || s == TargetState::Live || s == TargetState::Reconnecting;
}

QLabel *label(const QString &text, QWidget *parent, bool muted = false)
{
	auto *l = new QLabel(text, parent);
	l->setTextFormat(Qt::PlainText); // everything shown here can come from what the streamer typed
	l->setWordWrap(true);
	if (muted)
		l->setProperty("muted", true);
	return l;
}

QLabel *dot(const QColor &c, int size, int radius, QWidget *parent)
{
	auto *d = new QLabel(parent);
	d->setFixedSize(size, size);
	d->setStyleSheet(QStringLiteral("background:%1;border-radius:%2px;").arg(c.name()).arg(radius));
	return d;
}

void setPill(QLabel *pill, const QString &text, const QString &color, const QString &border)
{
	pill->setText(QStringLiteral("● ") + text);
	pill->setStyleSheet(QStringLiteral("color:%1;border-color:%2;").arg(color, border));
}

// A Rally on/off switch. Real button: keyboard, screen readers and focus all work.
class RallySwitch : public QAbstractButton {
public:
	explicit RallySwitch(QWidget *parent = nullptr) : QAbstractButton(parent)
	{
		setCheckable(true);
		setCursor(Qt::PointingHandCursor);
		setFocusPolicy(Qt::StrongFocus);
	}
	QSize sizeHint() const override { return {44, 26}; }

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		const QRectF track(1, 1, width() - 2, height() - 2);
		p.setPen(hasFocus() ? QPen(QColor("#F5F8FC"), 2) : Qt::NoPen);
		p.setBrush(isEnabled() ? (isChecked() ? QColor("#14B8A6") : QColor("#33456B")) : QColor("#263452"));
		p.drawRoundedRect(track, track.height() / 2, track.height() / 2);
		const qreal d = track.height() - 6;
		const qreal x = isChecked() ? track.right() - d - 3 : track.left() + 3;
		p.setPen(Qt::NoPen);
		p.setBrush(QColor("#F5F8FC"));
		p.drawEllipse(QRectF(x, track.top() + 3, d, d));
	}
};

} // namespace

RallyDock::RallyDock(QWidget *parent) : QWidget(parent)
{
	setObjectName(QStringLiteral("rallyDock"));
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet(QString::fromUtf8(kStyle));
	QFont base(QStringLiteral("Inter"));
	base.setPixelSize(13);
	setFont(base);
	setMinimumSize(320, 420);

	auto *root = new QVBoxLayout(this);
	root->setContentsMargins(0, 0, 0, 0);
	root->setSpacing(0);

	// Header: Rally mark, name, account state.
	auto *head = new QWidget(this);
	auto *hh = new QHBoxLayout(head);
	hh->setContentsMargins(14, 12, 14, 8);
	hh->setSpacing(10);
	auto *mark = new QLabel(head);
	char *markPath = obs_module_file("rally-mark.png");
	if (markPath) {
		mark->setPixmap(QPixmap(QString::fromUtf8(markPath))
					.scaled(26, 26, Qt::KeepAspectRatio, Qt::SmoothTransformation));
		bfree(markPath);
	}
	mark->setAccessibleName(QStringLiteral("Rally"));
	auto *title = new QLabel(QStringLiteral("Rally Suite"), head);
	title->setObjectName(QStringLiteral("title"));
	account_ = new QLabel(head);
	account_->setObjectName(QStringLiteral("pill"));
	setPill(account_, QStringLiteral("Not connected"), QStringLiteral("#9AA8BF"), QStringLiteral("#263452"));
	account_->setToolTip(QStringLiteral("Connecting your Rally account is coming next."));
	hh->addWidget(mark);
	hh->addWidget(title, 1);
	hh->addWidget(account_);
	root->addWidget(head);

	// Tabs: Multistream, Docks, Scenes (soon).
	auto *tabBar = new QWidget(this);
	tabBar->setObjectName(QStringLiteral("tabBar"));
	tabBar->setAttribute(Qt::WA_StyledBackground, true);
	auto *th = new QHBoxLayout(tabBar);
	th->setContentsMargins(8, 0, 8, 0);
	th->setSpacing(0);
	const QString names[3] = {QStringLiteral("Multistream"), QStringLiteral("Docks"),
				  QStringLiteral("Scenes · Soon")};
	for (int i = 0; i < 3; ++i) {
		tabs_[i] = new QPushButton(names[i], tabBar);
		tabs_[i]->setObjectName(QStringLiteral("tab"));
		tabs_[i]->setCheckable(true);
		th->addWidget(tabs_[i]);
		connect(tabs_[i], &QPushButton::clicked, this, [this, i]() { showTab(i); });
	}
	tabs_[2]->setEnabled(false);
	tabs_[2]->setToolTip(QStringLiteral("Scene control from Rally is coming soon."));
	th->addStretch(1);
	root->addWidget(tabBar);

	pages_ = new QStackedWidget(this);
	pages_->addWidget(buildMultistream());
	pages_->addWidget(buildDocks());
	root->addWidget(pages_, 1);

	// Footer: go live with OBS, open Rally.
	auto *foot = new QWidget(this);
	foot->setObjectName(QStringLiteral("tabBar"));
	auto *fh = new QHBoxLayout(foot);
	fh->setContentsMargins(14, 8, 14, 10);
	fh->setSpacing(10);
	autoStart_ = new RallySwitch(foot);
	autoStart_->setChecked(Multistream::get().autoStart());
	autoStart_->setAccessibleName(QStringLiteral("Go live with OBS"));
	connect(autoStart_, &QAbstractButton::toggled, this, [](bool on) { Multistream::get().setAutoStart(on); });
	auto *autoLabel = label(QStringLiteral("Go live with OBS"), foot);
	autoLabel->setToolTip(QStringLiteral("Your other platforms start and stop with OBS's Start Streaming button."));
	auto *open = new QPushButton(QStringLiteral("Open Rally"), foot);
	open->setObjectName(QStringLiteral("link"));
	open->setCursor(Qt::PointingHandCursor);
	connect(open, &QPushButton::clicked, this,
		[]() { QDesktopServices::openUrl(QUrl(QString::fromUtf8(kRallySuiteUrl))); });
	fh->addWidget(autoStart_);
	fh->addWidget(autoLabel, 1);
	fh->addWidget(open);
	root->addWidget(foot);

	clock_ = new QTimer(this);
	connect(clock_, &QTimer::timeout, this, [this]() { tick(); });
	clock_->start(1000);

	// Once a day: is there a newer Rally Suite on the official Releases page? (See update-check.hpp.)
	updates_ = new UpdateCheck(this, [this](const QString &version) {
		if (version.toStdString() == Multistream::get().skippedVersion())
			return;
		updateVersion_ = version;
		updateText_->setText(QStringLiteral("Rally Suite %1 is out.").arg(version));
		update_->show();
	});
	updates_->setEnabled(Multistream::get().checkUpdates());

	showTab(0);
	refresh();
}

QWidget *RallyDock::buildMultistream()
{
	auto *page = new QWidget(this);
	auto *v = new QVBoxLayout(page);
	v->setContentsMargins(14, 12, 14, 8);
	v->setSpacing(10);

	// Update bar: hidden until the daily check finds a newer release.
	update_ = new QWidget(page);
	update_->setObjectName(QStringLiteral("update"));
	update_->setAttribute(Qt::WA_StyledBackground, true);
	auto *uh = new QHBoxLayout(update_);
	uh->setContentsMargins(10, 6, 6, 6);
	uh->setSpacing(6);
	updateText_ = label(QString(), update_);
	auto *getIt = new QPushButton(QStringLiteral("Get it"), update_);
	getIt->setObjectName(QStringLiteral("primary"));
	getIt->setCursor(Qt::PointingHandCursor);
	getIt->setToolTip(QStringLiteral("Opens the official Releases page. Nothing installs automatically."));
	// Always the fixed official page, never a link from the internet.
	connect(getIt, &QPushButton::clicked, this,
		[]() { QDesktopServices::openUrl(QUrl(QString::fromLatin1(UpdateCheck::releasesPage()))); });
	auto *skip = new QPushButton(QStringLiteral("Skip"), update_);
	skip->setObjectName(QStringLiteral("link"));
	skip->setCursor(Qt::PointingHandCursor);
	connect(skip, &QPushButton::clicked, this, [this]() {
		Multistream::get().setSkippedVersion(updateVersion_.toStdString());
		update_->hide();
	});
	uh->addWidget(updateText_, 1);
	uh->addWidget(getIt);
	uh->addWidget(skip);
	update_->hide();
	v->addWidget(update_);

	auto *top = new QHBoxLayout();
	auto *words = new QVBoxLayout();
	words->setSpacing(0);
	auto *eyebrow = new QLabel(QStringLiteral("LIVE EVERYWHERE"), page);
	eyebrow->setObjectName(QStringLiteral("eyebrow"));
	timer_ = new QLabel(QStringLiteral("Not live"), page);
	timer_->setObjectName(QStringLiteral("timer"));
	words->addWidget(eyebrow);
	words->addWidget(timer_);
	liveCount_ = new QLabel(page);
	liveCount_->setObjectName(QStringLiteral("pill"));
	top->addLayout(words, 1);
	top->addWidget(liveCount_, 0, Qt::AlignVCenter);
	v->addLayout(top);

	banner_ = label(QString(), page);
	banner_->setObjectName(QStringLiteral("banner"));
	banner_->hide();
	v->addWidget(banner_);

	notice_ = label(QString(), page);
	notice_->setStyleSheet(QStringLiteral("color:#F59E0B;"));
	notice_->hide();
	v->addWidget(notice_);

	auto *scroll = new QScrollArea(page);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	auto *grid = new QWidget(scroll);
	tiles_ = new QGridLayout(grid);
	tiles_->setContentsMargins(0, 0, 0, 0);
	tiles_->setSpacing(10);
	tiles_->setAlignment(Qt::AlignTop);
	tiles_->setColumnStretch(0, 1);
	tiles_->setColumnStretch(1, 1);
	scroll->setWidget(grid);
	v->addWidget(scroll, 1);

	auto *keys = label(QStringLiteral("Stream keys stay on this PC. Rally never sees them."), page, true);
	v->addWidget(keys);
	return page;
}

QWidget *RallyDock::buildDocks()
{
	auto *page = new QWidget(this);
	auto *v = new QVBoxLayout(page);
	v->setContentsMargins(14, 12, 14, 8);
	v->setSpacing(10);

	auto *card = new QFrame(page);
	card->setObjectName(QStringLiteral("card"));
	auto *cv = new QVBoxLayout(card);
	cv->setContentsMargins(14, 14, 14, 14);
	cv->setSpacing(8);
	auto *h = label(QStringLiteral("Connect your Rally account"), card);
	h->setObjectName(QStringLiteral("cardTitle"));
	cv->addWidget(h);
	cv->addWidget(
		label(QStringLiteral("Coming next: connect with a short code, then add Rally docks here in one click. "
				     "For now, copy each dock's link from the Rally Suite page."),
		      card, true));
	auto *go = new QPushButton(QStringLiteral("Open Rally Suite"), card);
	go->setObjectName(QStringLiteral("primary"));
	go->setCursor(Qt::PointingHandCursor);
	connect(go, &QPushButton::clicked, this,
		[]() { QDesktopServices::openUrl(QUrl(QString::fromUtf8(kRallySuiteUrl))); });
	cv->addWidget(go);
	v->addWidget(card);

	auto *eyebrow = new QLabel(QStringLiteral("RALLY DOCKS"), page);
	eyebrow->setObjectName(QStringLiteral("eyebrow"));
	v->addWidget(eyebrow);

	const char *docks[][2] = {
		{"Rally Multichat", "Every platform's chat in one dock."},
		{"Live tools", "Polls, giveaways and ad break timing."},
		{"Stream Health", "Bitrate and dropped frames at a glance."},
		{"Redemptions", "Channel point and Rally Coins requests."},
		{"Tasks", "Your stream notes and to-dos."},
	};
	auto *list = new QFrame(page);
	list->setObjectName(QStringLiteral("card"));
	auto *lv = new QVBoxLayout(list);
	lv->setContentsMargins(12, 6, 12, 6);
	lv->setSpacing(0);
	for (const auto &d : docks) {
		auto *row = new QWidget(list);
		auto *rv = new QVBoxLayout(row);
		rv->setContentsMargins(0, 6, 0, 6);
		rv->setSpacing(1);
		auto *n = label(QString::fromUtf8(d[0]), row);
		n->setObjectName(QStringLiteral("rowName"));
		rv->addWidget(n);
		rv->addWidget(label(QString::fromUtf8(d[1]), row, true));
		lv->addWidget(row);
	}
	v->addWidget(list);
	v->addStretch(1);
	auto *checkUpdates =
		new QCheckBox(QStringLiteral("Tell me when a new Rally Suite is out (checks once a day)"), page);
	checkUpdates->setChecked(Multistream::get().checkUpdates());
	checkUpdates->setToolTip(QStringLiteral(
		"Asks GitHub for the latest release number. Sends nothing about you, installs nothing."));
	connect(checkUpdates, &QCheckBox::toggled, this, [this](bool on) {
		Multistream::get().setCheckUpdates(on);
		updates_->setEnabled(on);
		if (!on)
			update_->hide();
	});
	v->addWidget(checkUpdates);
	v->addWidget(label(QStringLiteral("Rally never asks for your stream keys or your OBS password."), page, true));
	return page;
}

void RallyDock::showTab(int index)
{
	for (int i = 0; i < 3; ++i)
		tabs_[i]->setChecked(i == index);
	pages_->setCurrentIndex(index);
}

void RallyDock::notice(const QString &text)
{
	notice_->setText(text);
	notice_->setVisible(!text.isEmpty());
}

void RallyDock::refresh()
{
	meta_.clear();
	mainMeta_ = nullptr;
	while (QLayoutItem *item = tiles_->takeAt(0)) {
		if (QWidget *w = item->widget())
			w->deleteLater();
		delete item;
	}

	Multistream &ms = Multistream::get();
	const auto targets = ms.targets();
	const bool mainLive = ms.mainLive();
	int index = 0;
	auto place = [&](QWidget *w) {
		tiles_->addWidget(w, index / 2, index % 2);
		++index;
	};

	// The main OBS stream, so every platform is on one screen.
	{
		std::string service = "OBS stream", server;
		if (obs_service_t *svc = obs_frontend_get_streaming_service()) {
			obs_data_t *s = obs_service_get_settings(svc);
			service = obs_data_get_string(s, "service");
			server = obs_data_get_string(s, "server");
			obs_data_release(s);
		}
		const Platform p = platformOf(server, service);
		auto *tile = new QFrame();
		tile->setObjectName(QStringLiteral("tile"));
		auto *tv = new QVBoxLayout(tile);
		tv->setContentsMargins(12, 12, 12, 12);
		tv->setSpacing(6);
		auto *row = new QHBoxLayout();
		row->addWidget(dot(p.color, 10, 3, tile));
		auto *name = label(p.label == "Custom" ? QStringLiteral("Main stream") : p.label, tile);
		name->setObjectName(QStringLiteral("tileName"));
		row->addWidget(name, 1);
		tv->addLayout(row);
		auto *state = label(mainLive ? QStringLiteral("Live · main") : QStringLiteral("Off · main"), tile);
		state->setStyleSheet(mainLive ? QStringLiteral("color:#2DD4BF;font-weight:700;")
					      : QStringLiteral("color:#9AA8BF;font-weight:700;"));
		tv->addWidget(state);
		mainMeta_ = label(QStringLiteral("OBS's Start Streaming"), tile, true);
		mainMeta_->setObjectName(QStringLiteral("mono"));
		tv->addWidget(mainMeta_);
		tv->addStretch(1);
		place(tile);
	}

	int live = mainLive ? 1 : 0;
	QString stopped;
	for (const RallyTarget &t : targets) {
		const TargetState s = ms.state(t.id);
		if (s == TargetState::Live)
			++live;
		const Platform p = platformOf(t.server, t.name);
		auto *tile = new QFrame();
		tile->setObjectName(QStringLiteral("tile"));
		tile->setProperty("state", s == TargetState::Failed                                         ? "failed"
					   : (s == TargetState::Reconnecting || s == TargetState::Starting) ? "retry"
													    : "");
		auto *tv = new QVBoxLayout(tile);
		tv->setContentsMargins(12, 12, 12, 12);
		tv->setSpacing(6);

		auto *row = new QHBoxLayout();
		row->setSpacing(8);
		row->addWidget(dot(p.color, 10, 3, tile));
		auto *name = label(QString::fromStdString(t.name.empty() ? p.label.toStdString() : t.name), tile);
		name->setObjectName(QStringLiteral("tileName"));
		row->addWidget(name, 1);
		auto *sw = new RallySwitch(tile);
		sw->setChecked(running(s));
		sw->setAccessibleName(QString::fromStdString(t.name) + QStringLiteral(" on or off"));
		const std::string id = t.id;
		connect(sw, &QAbstractButton::toggled, this, [this, id](bool on) {
			if (on)
				notice(QString::fromStdString(Multistream::get().start(id)));
			else {
				Multistream::get().stop(id);
				notice(QString());
			}
			QTimer::singleShot(0, this, [this]() { refresh(); });
		});
		row->addWidget(sw);
		tv->addLayout(row);

		QString stateText, color;
		switch (s) {
		case TargetState::Live:
			stateText = QStringLiteral("Live");
			color = QStringLiteral("#2DD4BF");
			break;
		case TargetState::Starting:
			stateText = QStringLiteral("Connecting…");
			color = QStringLiteral("#F59E0B");
			break;
		case TargetState::Reconnecting:
			stateText = QStringLiteral("Reconnecting…");
			color = QStringLiteral("#F59E0B");
			break;
		case TargetState::Failed:
			stateText = QStringLiteral("Stopped");
			color = QStringLiteral("#F87171");
			break;
		default:
			stateText = t.enabled ? QStringLiteral("Off") : QStringLiteral("Off · not in Start all");
			color = QStringLiteral("#9AA8BF");
		}
		auto *state = label(stateText, tile);
		state->setStyleSheet(QStringLiteral("color:%1;font-weight:700;").arg(color));
		tv->addWidget(state);

		const QString suffix = t.ownEncoder ? QStringLiteral(" · own") : QStringLiteral(" · shared");
		auto *meta = label(QString(), tile, true);
		meta->setObjectName(QStringLiteral("mono"));
		if (s == TargetState::Failed) {
			meta->setObjectName(QString()); // a sentence, not a number: regular type
			meta->setText(QString::fromStdString(ms.message(t.id)));
			if (stopped.isEmpty())
				stopped = name->text();
		} else if (s == TargetState::Live) {
			meta_[t.id] = {meta, suffix};
		} else {
			meta->setText(t.ownEncoder ? QStringLiteral("Own encoder · %1 kbps").arg(t.bitrate)
						   : QStringLiteral("Shares OBS's encoder"));
		}
		tv->addWidget(meta);
		tv->addStretch(1);

		if (!running(s)) {
			auto *fix = new QPushButton(
				s == TargetState::Failed ? QStringLiteral("Update key") : QStringLiteral("Edit"), tile);
			const RallyTarget copy = t;
			connect(fix, &QPushButton::clicked, this, [this, copy]() { edit(&copy); });
			tv->addWidget(fix, 0, Qt::AlignLeft);
		}
		place(tile);
	}

	auto *add = new QPushButton(QStringLiteral("+  Add platform"));
	add->setObjectName(QStringLiteral("addTile"));
	add->setCursor(Qt::PointingHandCursor);
	connect(add, &QPushButton::clicked, this, [this]() { edit(nullptr); });
	place(add);

	const int total = static_cast<int>(targets.size()) + 1;
	if (live == total)
		setPill(liveCount_, QStringLiteral("%1 of %2 live").arg(live).arg(total), QStringLiteral("#2DD4BF"),
			QStringLiteral("#1C5A5A"));
	else if (!stopped.isEmpty())
		setPill(liveCount_, QStringLiteral("%1 of %2 live").arg(live).arg(total), QStringLiteral("#F59E0B"),
			QStringLiteral("#6B4E1A"));
	else
		setPill(liveCount_, QStringLiteral("%1 of %2 live").arg(live).arg(total), QStringLiteral("#9AA8BF"),
			QStringLiteral("#263452"));

	if (!stopped.isEmpty()) {
		banner_->setText(stopped + QStringLiteral(" stopped.") +
				 (mainLive ? QStringLiteral(" Your main stream is fine.") : QString()));
		banner_->show();
	} else {
		banner_->hide();
	}
	tick();
}

void RallyDock::tick()
{
	Multistream &ms = Multistream::get();
	timer_->setText(ms.mainLive() ? clock(ms.mainUpSeconds()) : QStringLiteral("Not live"));

	if (mainMeta_ && ms.mainLive()) {
		if (obs_output_t *out = obs_frontend_get_streaming_output()) {
			const unsigned long long bytes = obs_output_get_total_bytes(out);
			const unsigned long long now = os_gettime_ns();
			if (mainSample_ && now > mainSample_ && bytes >= mainBytes_)
				mainMeta_->setText(mbps(static_cast<int>((bytes - mainBytes_) * 8ULL * 1000000ULL /
									 (now - mainSample_))) +
						   QStringLiteral(" · OBS"));
			mainBytes_ = bytes;
			mainSample_ = now;
			obs_output_release(out);
		}
	} else {
		mainSample_ = 0;
	}

	for (auto &entry : meta_) {
		const TargetStats st = ms.stats(entry.first);
		entry.second.label->setText(mbps(st.kbps) + entry.second.suffix + QStringLiteral("\nup ") +
					    clock(st.upSeconds));
	}
}

void RallyDock::edit(const RallyTarget *existing)
{
	RallyTarget t = existing ? *existing : RallyTarget{};

	QDialog dialog(this);
	dialog.setWindowTitle(existing ? QStringLiteral("Edit platform") : QStringLiteral("Add platform"));
	auto *form = new QFormLayout(&dialog);

	auto *preset = new QComboBox(&dialog);
	preset->addItem(QStringLiteral("Custom RTMP"), QString());
	preset->addItem(QStringLiteral("Twitch"), QStringLiteral("rtmp://live.twitch.tv/app"));
	preset->addItem(QStringLiteral("YouTube"), QStringLiteral("rtmps://a.rtmps.youtube.com:443/live2"));
	preset->addItem(QStringLiteral("Kick (paste your Stream URL)"), QString());

	auto *name = new QLineEdit(QString::fromStdString(t.name), &dialog);
	name->setMaxLength(40);
	auto *server = new QLineEdit(QString::fromStdString(t.server), &dialog);
	server->setPlaceholderText(QStringLiteral("rtmp://… or rtmps://…"));
	server->setMaxLength(static_cast<int>(Multistream::kMaxServer));
	auto *key = new QLineEdit(QString::fromStdString(t.key), &dialog);
	key->setEchoMode(QLineEdit::Password);
	key->setMaxLength(static_cast<int>(Multistream::kMaxKey));
	auto *show = new QCheckBox(QStringLiteral("Show key"), &dialog);
	connect(show, &QCheckBox::toggled, key, [key, show](bool on) {
		key->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
		// A shown key hides itself again after 10 seconds, in case this window is on stream.
		if (on)
			QTimer::singleShot(10000, show, [show]() { show->setChecked(false); });
	});
	auto *enabled = new QCheckBox(QStringLiteral("Go live here with OBS"), &dialog);
	enabled->setChecked(t.enabled);
	auto *own = new QCheckBox(QStringLiteral("Use its own encoder (more CPU, can drop frames)"), &dialog);
	own->setChecked(t.ownEncoder);
	auto *bitrate = new QSpinBox(&dialog);
	bitrate->setRange(500, 50000);
	bitrate->setSingleStep(500);
	bitrate->setSuffix(QStringLiteral(" kbps"));
	bitrate->setValue(t.bitrate);
	bitrate->setEnabled(t.ownEncoder);
	connect(own, &QCheckBox::toggled, bitrate, &QSpinBox::setEnabled);

	connect(preset, &QComboBox::currentIndexChanged, &dialog, [=](int i) {
		const QString url = preset->itemData(i).toString();
		if (!url.isEmpty())
			server->setText(url);
		if (name->text().isEmpty() && i > 0)
			name->setText(preset->itemText(i).section(' ', 0, 0));
	});

	auto *keyRow = new QHBoxLayout();
	keyRow->addWidget(key, 1);
	keyRow->addWidget(show);

	form->addRow(QStringLiteral("Platform"), preset);
	form->addRow(QStringLiteral("Name"), name);
	form->addRow(QStringLiteral("Server"), server);
	form->addRow(QStringLiteral("Stream key"), keyRow);
	form->addRow(QString(), enabled);
	form->addRow(QString(), own);
	form->addRow(QStringLiteral("Bitrate"), bitrate);
	auto *plain = new QLabel(
		QStringLiteral(
			"This server isn't encrypted. Your key is sent in plain text. Use rtmps:// if the platform offers it."),
		&dialog);
	plain->setWordWrap(true);
	plain->setStyleSheet(QStringLiteral("color:#F59E0B;"));
	auto checkPlain = [plain, server]() {
		const std::string s = server->text().trimmed().toStdString();
		plain->setVisible(Multistream::validServer(s) && !Multistream::encrypted(s));
	};
	connect(server, &QLineEdit::textChanged, plain, checkPlain);
	checkPlain();
	form->addRow(QString(), plain);
	auto *note = new QLabel(QStringLiteral("The key stays on this PC. Don't show this window on stream."), &dialog);
	note->setWordWrap(true);
	note->setProperty("muted", true);
	form->addRow(QString(), note);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
	buttons->button(QDialogButtonBox::Save)->setObjectName(QStringLiteral("primary"));
	QPushButton *removeBtn = nullptr;
	if (existing)
		removeBtn = buttons->addButton(QStringLiteral("Remove"), QDialogButtonBox::DestructiveRole);
	form->addRow(buttons);

	bool removeIt = false;
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
		if (!Multistream::validServer(server->text().trimmed().toStdString())) {
			QMessageBox::warning(&dialog, QStringLiteral("Rally Suite"),
					     QStringLiteral("The server must start with rtmp:// or rtmps://."));
			return;
		}
		if (!Multistream::validKey(key->text().trimmed().toStdString())) {
			QMessageBox::warning(
				&dialog, QStringLiteral("Rally Suite"),
				QStringLiteral(
					"Paste the stream key from your platform's dashboard. It can't contain spaces."));
			return;
		}
		dialog.accept();
	});
	if (removeBtn)
		connect(removeBtn, &QPushButton::clicked, &dialog, [&]() {
			if (QMessageBox::question(&dialog, QStringLiteral("Rally Suite"),
						  QStringLiteral("Remove this platform and its saved key?")) ==
			    QMessageBox::Yes) {
				removeIt = true;
				dialog.accept();
			}
		});

	if (dialog.exec() != QDialog::Accepted)
		return;
	if (removeIt) {
		Multistream::get().remove(t.id);
	} else {
		t.name = name->text().trimmed().toStdString();
		t.server = server->text().trimmed().toStdString();
		t.key = key->text().trimmed().toStdString();
		t.enabled = enabled->isChecked();
		t.ownEncoder = own->isChecked();
		t.bitrate = bitrate->value();
		Multistream::get().upsert(t);
	}
	refresh();
}
