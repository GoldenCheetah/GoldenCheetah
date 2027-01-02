# SPDX-License-Identifier: GPL-2.0-or-later
#
# Links the chart baseline program from the application's own object files, so
# it draws with exactly the code that was built. Run by baseline.py, or:
#
#    make -C src -f ../unittests/Charts/baseline/baseline.mk chart-baseline OUT=<folder>

include Makefile

BASELINE_SRC = ../unittests/Charts/baseline/baseline.cpp

# There is no window for the GPU to draw in off screen, so charts get a canvas that does without
$(OUT)/canvas.o: ../unittests/Charts/baseline/canvas.cpp ../unittests/Charts/engine/offscreen.h $(wildcard ChartEngine/*.h ChartEngine/rhi/*.h)
	$(CXX) -c $(CXXFLAGS) $(INCPATH) -o $@ ../unittests/Charts/baseline/canvas.cpp

$(OUT)/baseline.o: $(BASELINE_SRC) ../unittests/Charts/baseline/interaction.h ../unittests/Charts/baseline/definitions.h ../unittests/Charts/baseline/host.h ../unittests/Charts/baseline/compare.h ../unittests/Charts/baseline/engine.h ../unittests/Charts/baseline/tiles.h ../unittests/Charts/baseline/parameters.h ../unittests/Charts/baseline/grouping.h ../unittests/Charts/baseline/bars.h ../unittests/Charts/baseline/settings.h ../unittests/Charts/baseline/pfpv.h ../unittests/Charts/baseline/scatter.h ../unittests/Charts/baseline/was.h ../unittests/Charts/baseline/hrpw.h ../unittests/Charts/baseline/histogram.h ../unittests/Charts/baseline/distribution.h ../unittests/Charts/baseline/zonetiles.h ../unittests/Charts/baseline/ltm.h ../unittests/Charts/baseline/mixed.h ../unittests/Charts/baseline/planned.h ../unittests/Charts/baseline/durations.h ../unittests/Charts/baseline/linked.h ../unittests/Charts/baseline/activity.h Charts/ActivityChart.h Charts/ActivityChartWindow.h Charts/ActivitySeries.h ../unittests/Charts/baseline/scripts.h ../unittests/Charts/baseline/shipped.h Charts/ChartScript.h Charts/ScriptQueue.h Charts/ScriptOverviewItem.h Charts/RScript.h Charts/PythonScript.h Charts/RCanvas.h Core/Specification.h Charts/RetiredCharts.h Charts/LTMConvert.h Charts/ChartKinds.h Charts/Overview.h Charts/OverviewItems.h Charts/TileCompare.h Charts/ChartHost.h Charts/UserChartOverviewItem.h Gui/ChartSpace.h Gui/ChartPage.h Gui/AthleteView.h Core/main.cpp $(wildcard ChartEngine/*.h ChartEngine/rhi/*.h)
	$(CXX) -c $(CXXFLAGS) $(INCPATH) -o $@ $(BASELINE_SRC)

.PHONY: chart-baseline
chart-baseline: $(OUT)/chart-baseline

$(OUT)/chart-baseline: $(OUT)/baseline.o $(OUT)/canvas.o $(OBJECTS)
	$(LINK) $(LFLAGS) -o $@ $(filter-out main.o RhiCanvas.o,$(OBJECTS)) $(OBJCOMP) $(OUT)/baseline.o $(OUT)/canvas.o $(LIBS)
