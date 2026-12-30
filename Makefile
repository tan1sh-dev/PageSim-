# PageSim build. Windows (MinGW): mingw32-make   Linux/macOS: make
ifeq ($(origin CC),default)
  CC := gcc
endif
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SRC_LIB := $(filter-out src/main.c,$(wildcard src/*.c src/*/*.c))

ifeq ($(OS),Windows_NT)
  EXE  := .exe
  LIBS := -lws2_32
else
  EXE  :=
  LIBS := -lm
endif

APP   := pagesim$(EXE)
TESTS := pagesim_tests$(EXE)

.PHONY: all test serve clean

all: $(APP) $(TESTS)

$(APP): $(SRC_LIB) src/main.c $(wildcard src/*/*.h src/*.h)
	$(CC) $(CFLAGS) -o $@ src/main.c $(SRC_LIB) $(LIBS)

$(TESTS): $(SRC_LIB) tests/test_all.c $(wildcard src/*/*.h)
	$(CC) $(CFLAGS) -o $@ tests/test_all.c $(SRC_LIB) $(LIBS)

test: $(TESTS)
	./$(TESTS)

serve: $(APP)
	./$(APP) serve 8080 frontend

clean:
	rm -f pagesim pagesim.exe pagesim_tests pagesim_tests.exe
