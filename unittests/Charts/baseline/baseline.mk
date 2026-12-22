# SPDX-License-Identifier: GPL-2.0-or-later
#
# Links the chart baseline program from the application's own object files, so
# it draws with exactly the code that was built. Run by baseline.py, or:
#
#    make -C src -f ../unittests/Charts/baseline/baseline.mk chart-baseline OUT=<folder>

include Makefile

BASELINE_SRC = ../unittests/Charts/baseline/baseline.cpp

$(OUT)/baseline.o: $(BASELINE_SRC) ../unittests/Charts/baseline/interaction.h ../unittests/Charts/baseline/definitions.h ../unittests/Charts/baseline/host.h Core/main.cpp
	$(CXX) -c $(CXXFLAGS) $(INCPATH) -o $@ $(BASELINE_SRC)

chart-baseline: $(OUT)/baseline.o $(OBJECTS)
	$(LINK) $(LFLAGS) -o $(OUT)/chart-baseline $(filter-out main.o,$(OBJECTS)) $(OBJCOMP) $(OUT)/baseline.o $(LIBS)
