CXX = g++
CXXFLAGS = -std=c++14 -O3 -Wall
TARGET = ldv_test
SOURCES = main.cpp ldv_realoc.cpp
HEADERS = ldv_analysis.h utils.h

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET)

test: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)