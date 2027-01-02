TEMPLATE = subdirs

exists(unittests.pri) {
	include(unittests.pri)
}

equals(GC_UNITTESTS, active) {
	SUBDIRS += Charts/scriptQueue \
			   Cloud/wahoo \
			   Cloud/oauthState \
			   Core/seasonOffset \
			   Core/season \
			   Core/seasonParser \
			   Core/phaseMesocycle \
			   Core/seasons \
			   Core/units \
			   Core/utils \
			   Core/signalSafety \
			   Core/splineCrash \
			   Gui/calendarData \
			   Gui/tileGrid \
			   Metrics/pdModel
	CONFIG += ordered
} else {
	message("Unittests are disabled; to enable copy unittests/unittests.pri.in to unittests/unittests.pri")
}
