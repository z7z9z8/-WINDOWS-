CROSS ?= x86_64-w64-mingw32-
CC = $(CROSS)gcc
WINDRES = $(CROSS)windres
CFLAGS = -std=c11 -Os -Wall -Wextra -Werror -finput-charset=UTF-8
MiniTask.exe: monitor.c metrics.h app.res
	$(CC) $(CFLAGS) -municode -mwindows -s -Wl,--no-insert-timestamp,--nxcompat,--dynamicbase,--high-entropy-va monitor.c app.res -o $@ -lgdi32 -luser32

app.res: app.rc app.manifest app.ico cpu.ico memory.ico temp.ico
	$(WINDRES) --preprocessor=$(CC) --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED -O coff app.rc app.res

test_windows.exe: test_windows.c test_resources.h monitor.c metrics.h app.res
	$(CC) $(CFLAGS) -municode test_windows.c app.res -o $@ -lgdi32 -luser32
