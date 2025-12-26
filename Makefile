# This MakeFile implementation is inspired by the tutorial exercice T8 - Systemc und C

# source files
C_SOURCE := src/main.c

CPP_SOURCE := src/simulation.cpp 

# object files
C_OBJECT := src/main.o

CPP_OBJECT := src/simulation.o

# header file
HEADER := src/cache.hpp

# target name
TARGET = cache_sim 

# Path to our systemc installation : The project folder must be in the same folder where systemc is installed
SCPATH := ../systemc

# Flags for the cpp compiler
CPP_FLAGS := -std=c++14  -I$(SCPATH)/include -L$(SCPATH)/lib -lsystemc -lm

# clang++ or g++
CPP := $(shell command -v g++ || command -v clang++)
ifeq ($(strip $(CPP)),)
    $(error Neither clang++ nor g++ is available. Exiting.)
endif

# clang or gcc
CC := $(shell command -v gcc || command -v clang)
ifeq ($(strip $(CC)),)
    $(error Neither clang nor gcc is available. Exiting.)
endif

# Add rpath except for MacOS
UNAME_S := $(shell uname -s)

ifneq ($(UNAME_S), Darwin)
    CPP_FLAGS += -Wl,-rpath=$(SCPATH)/lib
endif

# c file compilation 
src/%.o: src/%.c
	$(CC) -c $(C_SOURCE) -o $(C_OBJECT)
# cpp file compilation
src/%.o: src/%.cpp $(HEADER)
	$(CPP) $(CPP_FLAGS) -c $(CPP_SOURCE) -o $(CPP_OBJECT)

# link object files to executable
$(TARGET): $(C_OBJECT) $(CPP_OBJECT) $(HEADER)
	$(CPP) $(CPP_FLAGS) $(C_OBJECT) $(CPP_OBJECT) -o $(TARGET)


all: $(TARGET)

# clean up
clean:
	rm -f $(TARGET)
	rm -rf src/*.o

.PHONY: clean all

