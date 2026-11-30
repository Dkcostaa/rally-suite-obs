// Rally Suite for OBS Studio. Copyright (C) 2026 Danny Costa.
// This program is free software; you can redistribute it and/or modify it under the terms of the GNU General
// Public License as published by the Free Software Foundation; either version 2 of the License, or (at your
// option) any later version. See LICENSE.

#include "multistream.hpp"
#include "rally-dock.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <util/config-file.h>

#include <QDockWidget>
#include <QMainWindow>
#include <QMetaObject>
#include <QPointer>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("rally-suite", "en-US")

namespace {

QPointer<RallyDock> dock;

void onFrontendEvent(enum obs_frontend_event event, void *)
{
	Multistream &ms = Multistream::get();
	switch (event) {
	case OBS_FRONTEND_EVENT_STREAMING_STARTED:
		ms.setMainLive(true);
		if (ms.autoStart()) {
			const auto problems = ms.startEnabled();
			if (dock && !problems.empty())
				dock->notice(QString::fromStdString(problems.front()));
		}
		break;
	case OBS_FRONTEND_EVENT_STREAMING_STOPPING:
		if (ms.autoStart())
			ms.stopAll();
		break;
	case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
		ms.setMainLive(false);
		if (dock)
			dock->refresh();
		break;
	case OBS_FRONTEND_EVENT_FINISHED_LOADING: {
		// New docks start hidden in OBS. Show Rally Suite once so people find it; after that OBS remembers.
#if LIBOBS_API_MAJOR_VER >= 31
		config_t *cfg = obs_frontend_get_user_config(); // per-user settings (OBS 31+)
#else
		config_t *cfg = obs_frontend_get_global_config();
#endif
		if (cfg && dock && !config_get_bool(cfg, "RallySuite", "DockShown")) {
			if (auto *frame = qobject_cast<QDockWidget *>(dock->parentWidget()))
				frame->setVisible(true);
			config_set_bool(cfg, "RallySuite", "DockShown", true);
			config_save_safe(cfg, "tmp", nullptr);
		}
		break;
	}
	case OBS_FRONTEND_EVENT_EXIT:
		ms.shutdown();
		break;
	default:
		break;
	}
}

} // namespace

const char *obs_module_name(void)
{
	return "Rally Suite";
}

const char *obs_module_description(void)
{
	return obs_module_text("Description");
}

bool obs_module_load(void)
{
	Multistream::get().load();

	auto *main = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	dock = new RallyDock(main);
	// Output signals arrive on OBS threads; repaint the dock on the UI thread.
	Multistream::get().setListener([](const std::string &, TargetState, const std::string &) {
		if (dock)
			QMetaObject::invokeMethod(
				dock.data(),
				[] {
					if (dock)
						dock->refresh();
				},
				Qt::QueuedConnection);
	});
	if (!obs_frontend_add_dock_by_id("rally-suite", obs_module_text("DockTitle"), dock.data())) {
		blog(LOG_WARNING, "[rally-suite] could not add the dock");
		delete dock.data();
		return false;
	}

	obs_frontend_add_event_callback(onFrontendEvent, nullptr);
	blog(LOG_INFO, "[rally-suite] loaded version %s", RALLY_SUITE_VERSION);
	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(onFrontendEvent, nullptr);
	Multistream::get().shutdown();
}
