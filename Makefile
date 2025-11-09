CXX = g++
CXXFLAGS = -O2

ifeq ($(OS),Windows_NT)
	SRC = pkgdump.cpp
	TARGET = pkgdump.exe
else
	TARGET = pkgdump
# Add -I . on non-Windows to include our "io.h" shim, and define strcmpi
	SRC = pkgdump.cpp io.h
    CXXFLAGS += -Dstrcmpi=strcasecmp -I .
endif

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC)