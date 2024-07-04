# Modify this based on where you cloned and build llvm,
BUILD_PATH=${HOME}/llvm-project

# Binaries.
LLVM_CONFIG=${BUILD_PATH}/build/bin/llvm-config
CXX=${BUILD_PATH}/build/bin/clang++
OPT=${BUILD_PATH}/build/bin/opt

# Flags
CXXFLAGS= `$(LLVM_CONFIG) --cppflags` -fPIC -fno-rtti -std=c++17 -O1
LDFLAGS=`$(LLVM_CONFIG) --ldflags` -Wl,-znodelete

# LLVM Pass
source=PGOBallLaurusInitialisation
passname=ball-larus-path-profiler

# Example to run on.
example=example2

ifdef VERBOSE
.SILENT:
endif

.PHONY: test 

all: build test runpass visual execute

build: src/$(source).cpp 
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c src/$(source).cpp -o build/$(source).cpp.o
	$(CXX) $(CXXFLAGS) -shared src/$(source).cpp -o build/$(source).cpp.so $(LDFLAGS)

test:
	mkdir -p IRCode/bitcode IRCode/LLCode
	$(CXX) -c -emit-llvm $(CXXFLAGS) examples/$(example).cpp -o IRCode/bitcode/$(example).bc
	$(CXX) -S -emit-llvm $(CXXFLAGS) examples/$(example).cpp -o IRCode/LLCode/$(example).ll

runpass: test
	echo "=== Building Tests ===" 
	${OPT} -load-pass-plugin=build/$(source).cpp.so -passes='$(passname)' -S < IRCode/bitcode/$(example).bc > IRCode/LLCode/$(example)_instrumented.ll

visual: 
	mkdir -p pdfs
	${OPT} -p dot-cfg --cfg-func-name=main IRCode/LLCode/$(example).ll -disable-output
	mv .main.dot pdfs/$(example).original.dot

	${OPT} -p dot-cfg --cfg-func-name=main IRCode/LLCode/$(example)_instrumented.ll -disable-output
	mv .main.dot pdfs/$(example).instrumented.dot

	dot -T pdf pdfs/$(example).original.dot -o pdfs/$(example).original.pdf
	dot -T pdf pdfs/$(example).instrumented.dot -o pdfs/$(example).instrumented.pdf
	rm -rf pdfs/*.dot

execute:
	mkdir -p bin
	$(CXX) $(CXXFLAGS) IRCode/LLCode/$(example)_instrumented.ll -o bin/$(example)_instrumented.out

clean: 
	rm -rf build/* bin/* IRCode/* pdfs/*
