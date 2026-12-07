# Makefile for stud_sys with ncurses support
# Usage: make             (bez MQTT)
#        make MQTT=1      (z MQTT, wymaga paho-mqtt-c)
#        make clean

CC     = gcc
CFLAGS = -D_NCURSES_ -I. -Iblank -Iopcjesys -Wall -Wextra
# ncursesw (znaki Unicode); na macOS systemowe libncurses ma juz szerokie znaki
ifeq ($(shell uname),Darwin)
LDFLAGS = -lncurses -lm
else
LDFLAGS = -lncursesw -lm
endif
TARGET  = stud_sys
OBJDIR  = obj
DOC_VERSION := $(shell git rev-parse --short HEAD 2>/dev/null || echo unknown)
DOC_DATE := $(shell date +%F)

# ----------------------------------------------------------------
# Jezyk TUI (TUI_LANG=PL domyslnie, TUI_LANG=EN dla wersji angielskiej)
# Mapuje sie na LANG_PL / LANG_EN w loc.h.
# Uwaga: nie uzywamy nazwy LANG, bo to standardowa zmienna srodowiska Unix.
# ----------------------------------------------------------------
TUI_LANG ?= PL
CFLAGS += -DLANG_$(TUI_LANG)

# ----------------------------------------------------------------
# Opcjonalna obsluga MQTT (wymaga biblioteki paho-mqtt-c)
#   macOS:  brew install paho-mqtt-c
#   Linux:  sudo apt-get install libpaho-mqtt-dev
# ----------------------------------------------------------------
MQTT ?= 0
ifeq ($(MQTT),1)
    # Wykryj prefix: pkg-config → brew → /usr/local
    PAHO_PREFIX := $(shell pkg-config --variable=prefix paho-mqtt3c 2>/dev/null)
    ifeq ($(PAHO_PREFIX),)
        PAHO_PREFIX := $(shell brew --prefix paho-mqtt-c 2>/dev/null)
    endif
    ifeq ($(PAHO_PREFIX),)
        PAHO_PREFIX := /usr/local
    endif
    CFLAGS  += -D_MQTT_ -I$(PAHO_PREFIX)/include
    LDFLAGS += -L$(PAHO_PREFIX)/lib -lpaho-mqtt3c
    MQTT_SRC = mqtt_pub.c
else
    MQTT_SRC =
endif

# ----------------------------------------------------------------
# Pliki zrodlowe
# ----------------------------------------------------------------
SRCS = core.c \
       scheduler.c \
       zlecenia.c \
       konfig.c \
       blank/term_ncurses.c \
       blank/wewy.c \
       blank/wewy_pola.c \
       blank/wewy_raporty.c \
       blank/wewy_dane.c \
       blank/wewy_blankiet.c \
       blank/wewy_liczby.c \
       budz.c \
       ui_wpis.c \
       admin.c \
       sys_rap.c \
       desktop.c \
       sprawdz.c \
       rap_bl.c \
       randf.c \
       mqtt_pub.c \
       sensor_sim.c \
       sparkline.c \
       tv.c \
       tv_menu.c \
       powiadom.c \
       rtlog.c \
       konta.c \
       login.c \
       zadania.c \
       reguly.c \
       zad_dialog.c \
       third_party/cjson/cJSON.c

OBJS = $(patsubst %.c,$(OBJDIR)/%.o,$(filter %.c,$(SRCS))) \
       $(patsubst %.C,$(OBJDIR)/%.o,$(filter %.C,$(SRCS)))

# ----------------------------------------------------------------
# Przebudowa po zmianie flag (np. TUI_LANG=EN, MQTT=1, inny CC).
# Porownanie odbywa sie przy wczytywaniu makefile, zanim make zacznie
# porownywac czasy plikow: gdy flagi sa inne niz przy poprzednim buildzie,
# obiekty i program sa usuwane i budowane od nowa.
# ----------------------------------------------------------------
BUILD_FLAGS := $(CC) $(CFLAGS) $(LDFLAGS)
FLAGS_STAMP := $(OBJDIR)/.build-flags
ifneq ($(MAKECMDGOALS),clean)
ifneq ($(shell cat $(FLAGS_STAMP) 2>/dev/null),$(BUILD_FLAGS))
$(shell rm -rf $(OBJDIR) $(TARGET); mkdir -p $(OBJDIR); echo '$(BUILD_FLAGS)' > $(FLAGS_STAMP))
endif
endif

$(shell mkdir -p $(OBJDIR)/blank $(OBJDIR)/opcjesys)

# Zaleznosci od naglowkow generuje kompilator (-MMD -MP -> pliki .d)
DEPFLAGS = -MMD -MP

# GNU Make 3.x (systemowy na macOS) porownuje czasy plikow z dokladnoscia
# do 1 s: naglowek zmieniony w tej samej sekundzie, w ktorej skonczyl sie
# build, nie wymusza przebudowy (issue #86). Po linkowaniu czekamy wiec
# 1 s, zeby kazda pozniejsza zmiana byla nowsza od obiektow.
TS_GUARD := $(if $(filter 3.%,$(MAKE_VERSION)),sleep 1,true)

.PHONY: all clean test docs-pdf

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@$(TS_GUARD)
	@echo "Build complete: $(TARGET)"
	@echo "Run with: ./$(TARGET)"

$(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJDIR)/%.o: %.C
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -x c -c $< -o $@

clean:
	rm -rf $(OBJDIR) $(TARGET)
	@echo "Clean complete"

# ----------------------------------------------------------------
# Lekkie testy regresyjne schedulera. Core jest kompilowany ponownie
# z przemianowana funkcja main, aby test mogl dostarczyc wlasny punkt wejscia.
# ----------------------------------------------------------------
TEST_OBJDIR = $(OBJDIR)/test
TEST_SCHEDULER_TARGET = $(TEST_OBJDIR)/test_scheduler
TEST_TERMINAL_TARGET = $(TEST_OBJDIR)/test_terminal
TEST_CORE_OBJ = $(TEST_OBJDIR)/core.o
TEST_APP_OBJS = $(filter-out $(OBJDIR)/core.o,$(OBJS))

$(TEST_CORE_OBJ): core.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -Dmain=stud_sys_app_main -c $< -o $@

$(TEST_OBJDIR)/test_scheduler.o: tests/test_scheduler.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(TEST_SCHEDULER_TARGET): $(TEST_CORE_OBJ) $(TEST_APP_OBJS) $(TEST_OBJDIR)/test_scheduler.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@$(TS_GUARD)

$(TEST_OBJDIR)/test_terminal.o: tests/test_terminal.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c $< -o $@

$(TEST_TERMINAL_TARGET): $(TEST_CORE_OBJ) $(TEST_APP_OBJS) $(TEST_OBJDIR)/test_terminal.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@$(TS_GUARD)

test: $(TEST_SCHEDULER_TARGET) $(TEST_TERMINAL_TARGET)
	$(TEST_SCHEDULER_TARGET)
	$(TEST_TERMINAL_TARGET)

run: $(TARGET)
	./$(TARGET)

docs-pdf:
	@mkdir -p docs/pdf docs/assets
	cd docs/assets && xelatex -interaction=nonstopmode -halt-on-error stud_sys_logo.tex >/dev/null
	@rm -f docs/assets/stud_sys_logo.aux docs/assets/stud_sys_logo.log
	sed -e 's/@DOC_VERSION@/$(DOC_VERSION)/g' -e 's/@DOC_DATE@/$(DOC_DATE)/g' docs/pdf_header.tex.in > docs/.pdf_header.generated.tex
	sed -e 's/@DOC_VERSION@/$(DOC_VERSION)/g' -e 's/@DOC_DATE@/$(DOC_DATE)/g' docs/title_page.md.in > docs/.title_page.generated.md
	sed -e 's/@DOC_VERSION@/$(DOC_VERSION)/g' -e 's/@DOC_DATE@/$(DOC_DATE)/g' docs/presentation_title_page.md.in > docs/.presentation_title_page.generated.md
	sed -e 's/@DOC_VERSION@/$(DOC_VERSION)/g' -e 's/@DOC_DATE@/$(DOC_DATE)/g' docs/defense_title_page.md.in > docs/.defense_title_page.generated.md
	pandoc docs/user_guide.md -o docs/pdf/user_guide.pdf --pdf-engine=xelatex -H docs/.pdf_header.generated.tex
	pandoc docs/presentation_budzik.md -o docs/pdf/presentation_budzik.pdf --pdf-engine=xelatex -H docs/.pdf_header.generated.tex
	pandoc docs/operator_cheatsheet.md -o docs/pdf/operator_cheatsheet.pdf --pdf-engine=xelatex -H docs/.pdf_header.generated.tex
	pandoc docs/.title_page.generated.md docs/quick_start.md docs/user_guide.md docs/operator_cheatsheet.md docs/presentation_budzik.md -o docs/pdf/stud_sys_docs_bundle.pdf --pdf-engine=xelatex -H docs/.pdf_header.generated.tex
	pandoc docs/.presentation_title_page.generated.md docs/operator_cheatsheet.md docs/presentation_budzik.md -o docs/pdf/stud_sys_presentation_pack.pdf --pdf-engine=xelatex -H docs/.pdf_header.generated.tex
	pandoc docs/.defense_title_page.generated.md docs/operator_cheatsheet.md docs/defense_pack.md -o docs/pdf/stud_sys_defense_pack.pdf --pdf-engine=xelatex -H docs/.pdf_header.generated.tex
	@echo "PDF export complete: docs/pdf/"

.SUFFIXES: .c .C .o

# Zaleznosci od naglowkow wygenerowane przez -MMD
-include $(shell find $(OBJDIR) -name '*.d' 2>/dev/null)
