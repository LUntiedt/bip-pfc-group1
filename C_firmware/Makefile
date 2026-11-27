# Command-line build (alternative to CCS). Output: build/pfc.out
# Usage: make            (compiler path can be overridden: make CG=/path/to/ti-cgt-c2000_x.y.z)
#        make test       control algorithm test on the PC (gcc/clang)

CG ?= /Applications/ti/ccs2110/ccs/tools/compiler/ti-cgt-c2000_25.11.1.LTS
CC  = $(CG)/bin/cl2000

CFLAGS = -v28 -ml -mt --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu0 --fp_mode=relaxed --gen_func_subsections=on --c11 --abi=eabi \
         -O2 --define=CPU1 --define=DEBUG --diag_warning=225 --diag_suppress=10063 --display_error_number \
         -I$(CG)/include -Isrc -Iti -Iti/driverlib
LFLAGS = -z --entry_point code_start --stack_size=0x3F8 --heap_size=0x200 \
         -i$(CG)/lib --reread_libs --warn_sections

SRC = src/main.c src/control.c src/hw.c ti/device.c ti/f28004x_codestartbranch.asm
OBJ = $(patsubst %,build/%.obj,$(notdir $(basename $(SRC))))

build/pfc.out: $(OBJ) ti/28004x_generic_ram_lnk.cmd
	$(CC) $(CFLAGS) $(LFLAGS) -m build/pfc.map -o $@ $(OBJ) \
	      ti/28004x_generic_ram_lnk.cmd ti/driverlib/driverlib_eabi.lib -llibc.a

build/%.obj: src/%.c src/*.h | build
	$(CC) $(CFLAGS) --obj_directory=build -c $<
build/%.obj: ti/%.c | build
	$(CC) $(CFLAGS) --obj_directory=build -c $<
build/%.obj: ti/%.asm | build
	$(CC) $(CFLAGS) --obj_directory=build -c $<

build:
	mkdir -p build

test:
	cc -O1 -Wall -Isrc -o build/test_control test/test_control.c src/control.c -lm && ./build/test_control

clean:
	rm -rf build

.PHONY: test clean
