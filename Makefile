EXE=translate

$(EXE): main.c memory.h
	cc -O3 -Wall -o $(EXE) $<

format:
	clang-format -style=file -i *.c

clean:
	rm -f $(EXE)