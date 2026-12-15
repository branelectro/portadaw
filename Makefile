CXX      ?= g++
CXXFLAGS ?= -O2 -ffast-math
CXXFLAGS += -std=c++20 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
PKG      ?= pkg-config
GUI_CFLAGS = $(shell $(PKG) --cflags gtk+-3.0 jack sndfile)
GUI_LIBS   = $(shell $(PKG) --libs gtk+-3.0 jack sndfile)
DSP_CFLAGS = $(shell $(PKG) --cflags sndfile)
DSP_LIBS   = $(shell $(PKG) --libs sndfile)

B = build
DSP_OBJ = $(B)/tape.o $(B)/engine.o $(B)/export.o
APP_OBJ = $(B)/audio.o $(B)/gui.o $(B)/main.o
PREFIX ?= $(HOME)/.local

all: $(B)/portadaw414

$(B):
	mkdir -p $(B)

# Checked on every build; rewritten (and so recompiled) only when it changes.
$(B)/version.h: FORCE | $(B)
	@echo "#define PORTADAW_VERSION \"$$(./version.sh)\"" > $@.tmp
	@cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@

$(DSP_OBJ): $(B)/%.o: src/%.cpp src/*.h | $(B)
	$(CXX) $(CXXFLAGS) $(DSP_CFLAGS) -c $< -o $@

$(APP_OBJ): $(B)/%.o: src/%.cpp src/*.h $(B)/version.h | $(B)
	$(CXX) $(CXXFLAGS) $(GUI_CFLAGS) -I$(B) -c $< -o $@

$(B)/portadaw414: $(DSP_OBJ) $(APP_OBJ)
	$(CXX) $(CXXFLAGS) $^ $(GUI_LIBS) $(LDFLAGS) -pthread -o $@

$(B)/test_engine: tests/test_engine.cpp $(DSP_OBJ)
	$(CXX) $(CXXFLAGS) $(DSP_CFLAGS) $^ $(DSP_LIBS) $(LDFLAGS) -o $@

test: $(B)/test_engine
	$(B)/test_engine

$(B)/test_ui: tests/test_ui.cpp src/gui.cpp src/*.h $(DSP_OBJ) $(B)/audio.o $(B)/version.h
	$(CXX) $(CXXFLAGS) $(GUI_CFLAGS) -I$(B) tests/test_ui.cpp $(DSP_OBJ) $(B)/audio.o $(GUI_LIBS) $(LDFLAGS) -pthread -o $@

# Runs the panel against an off-screen display and a throwaway home folder.
uitest: $(B)/test_ui
	rm -rf $(B)/uihome && mkdir -p $(B)/uihome
	broadwayd :7 >/dev/null 2>&1 & echo $$! > $(B)/broadway.pid; sleep 1; \
	HOME="$(CURDIR)/$(B)/uihome" XDG_CONFIG_HOME="$(CURDIR)/$(B)/uihome/.config" GDK_BACKEND=broadway BROADWAY_DISPLAY=:7 \
	$(B)/test_ui; rc=$$?; kill `cat $(B)/broadway.pid`; exit $$rc

install: $(B)/portadaw414
	install -Dm755 $(B)/portadaw414 $(PREFIX)/bin/portadaw414
	install -Dm644 packaging/portadaw414.svg $(PREFIX)/share/icons/hicolor/scalable/apps/portadaw414.svg
	mkdir -p $(PREFIX)/share/applications
	sed -e 's|@BIN@|$(PREFIX)/bin/portadaw414|' -e "s|@VERSION@|$$(./version.sh)|" packaging/portadaw414.desktop > $(PREFIX)/share/applications/portadaw414.desktop

uninstall:
	rm -f $(PREFIX)/bin/portadaw414 $(PREFIX)/share/applications/portadaw414.desktop $(PREFIX)/share/icons/hicolor/scalable/apps/portadaw414.svg

clean:
	rm -rf $(B)

FORCE:

.PHONY: all test uitest install uninstall clean
