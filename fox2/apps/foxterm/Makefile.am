## Process this file with automake to produce Makefile.in

AM_CXXFLAGS = @X_CFLAGS@
INCLUDES = -I$(top_srcdir)/include -I$(top_builddir)/include
LDADD = $(top_builddir)/lib/libFOX-2.0.la -lm

bin_PROGRAMS = foxterm
man_MANS = foxterm.1

if COND_OSWINDOWS
foxterm_LDFLAGS = -mwindows
endif

foxterm_SOURCES = \
icons.h \
HistoryDialog.h \
HistoryDialog.cpp \
HistoryView.h \
HistoryView.cpp \
LcarsButton.h \
LcarsButton.cpp \
LcarsFrame.h \
LcarsFrame.cpp \
LcarsPalette.h \
LcarsPalette.cpp \
Profiles.h \
Profiles.cpp \
RailShells.h \
RailShells.cpp \
RailShells_win32.cpp \
TerminalTabBar.h \
TerminalTabBar.cpp \
TerminalWindow.h \
TerminalWindow.cpp \
main.cpp

EXTRA_DIST = foxterm.1 lcars-icon.svg fonts

all-local:
	$(MKDIR_P) "$(builddir)/fonts"
	if test "$(srcdir)" != "$(builddir)"; then cp -R "$(srcdir)/fonts/." "$(builddir)/fonts/"; fi

install-data-local:
	$(MKDIR_P) "$(DESTDIR)$(datadir)/foxterm/fonts"
	cp -R "$(srcdir)/fonts/." "$(DESTDIR)$(datadir)/foxterm/fonts/"

uninstall-local:
	rm -rf "$(DESTDIR)$(datadir)/foxterm/fonts"
