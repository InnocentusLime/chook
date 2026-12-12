CFLAGS = -Wall -Iinclude -std=c23
CFLAGS += -D_GNU_SOURCE

GAME_GLOBS 		= game/*.[c]
GAME_SRCS 		= $(wildcard $(GAME_GLOBS))
GAME_OBJ_NAMES 	= $(patsubst game/%,game/%.o,$(basename $(GAME_SRCS)))
GAME_OBJS 	= $(addprefix bin/obj/, $(sort $(GAME_OBJ_NAMES)))
GAME_OBJ_DIRS 	= $(sort $(patsubst %/,%,$(dir $(GAME_OBJS))))

$(GAME_OBJS) bin/game: | $(GAME_OBJ_DIRS)

.PHONY: build
build: bin/game

.PHONY: run
run: bin/game
	./bin/game

bin/game: $(GAME_OBJS)
	cc -o $@ $^ -lSDL3 -lm

$(GAME_OBJ_DIRS):
	mkdir -p $@

bin/obj/%.o: %.c
	cc $(CFLAGS) -c $< -o $@

.PHONY: print-vars
print-vars:
	@echo $(GLOBS)
	@echo $(SRCS)
	@echo $(GAME_OBJS)
	@echo $(GAME_OBJ_NAMES)
	@echo $(GAME_OBJ_DIRS)

.PHONY: clean
clean:
	rm -rf bin/
