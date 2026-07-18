CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -fPIC
LDFLAGS  := -pthread

LIB_NAME := liblogger.so
APP_NAME := logapp

.PHONY: all lib app clean

all: lib app

# --- Сборка динамической библиотеки ---
lib: $(LIB_NAME)

$(LIB_NAME): logger.o
	$(CXX) -shared -o $@ $^

logger.o: logger.cpp logger.h
	$(CXX) $(CXXFLAGS) -c logger.cpp -o $@

# --- Сборка тестового приложения ---
app: $(APP_NAME)

$(APP_NAME): main.o $(LIB_NAME)
	$(CXX) -o $@ main.o -L. -llogger -Wl,-rpath,'$$ORIGIN' $(LDFLAGS)

main.o: main.cpp logger.h
	$(CXX) $(CXXFLAGS) -c main.cpp -o $@

# --- Очистка ---
clean:
	rm -f *.o $(LIB_NAME) $(APP_NAME)
