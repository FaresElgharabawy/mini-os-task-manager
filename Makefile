CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -pthread
BIN = phase1_processes phase2_ipc_threads phase3_scheduling_memory_storage phase4_integration

all: $(BIN)

phase1_processes: phases/phase1_processes.c
	$(CC) $(CFLAGS) -o $@ $<

phase2_ipc_threads: phases/phase2_ipc_threads.c
	$(CC) $(CFLAGS) -o $@ $<

phase3_scheduling_memory_storage: phases/phase3_scheduling_memory_storage.c
	$(CC) $(CFLAGS) -o $@ $<

phase4_integration: phases/phase4_integration.c
	$(CC) $(CFLAGS) -o $@ $<

run: phase4_integration
	./phase4_integration

evidence: all
	sh scripts/run-phases.sh

clean:
	rm -f $(BIN) final_report.txt history.txt

.PHONY: all run evidence clean
