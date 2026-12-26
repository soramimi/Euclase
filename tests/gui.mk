# Run from the Linux qmake build directory with make -f Makefile -f ../tests/gui.mk check-mask-gui
.PHONY: check-mask-gui
check-mask-gui: $(filter-out main.o,$(OBJECTS))
	$(CXX) $(CXXFLAGS) $(INCPATH) -fPIC ../tests/quick_mask_gui.cpp $^ $(LFLAGS) $(LIBS) \
		$(shell pkg-config --cflags --libs Qt6Test) -o quick_mask_gui
	QT_QPA_PLATFORM=offscreen OMP_NUM_THREADS=2 ./quick_mask_gui
