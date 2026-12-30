CC     ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -D_DEFAULT_SOURCE
SRC    := ../../main
INC    := -I$(SRC)

.PHONY: test wav clean

test: test_press_detector test_chime_synth
	@for f in press_detector.c press_detector.h chime_synth.c chime_synth.h; do \
	  diff -q $(SRC)/$$f ../../arduino/doorbell24vac/$$f || exit 1; done; echo "sketch logic files match main/"
	./test_press_detector
	./test_chime_synth

test_press_detector: test_press_detector.c $(SRC)/press_detector.c $(SRC)/press_detector.h
	$(CC) $(CFLAGS) $(INC) -o $@ test_press_detector.c $(SRC)/press_detector.c

test_chime_synth: test_chime_synth.c $(SRC)/chime_synth.c $(SRC)/chime_synth.h
	$(CC) $(CFLAGS) $(INC) -o $@ test_chime_synth.c $(SRC)/chime_synth.c -lm

render_wav: render_wav.c $(SRC)/chime_synth.c $(SRC)/chime_synth.h
	$(CC) $(CFLAGS) $(INC) -o $@ render_wav.c $(SRC)/chime_synth.c -lm

# Writes chime.wav next to this Makefile. Override: make wav VOLUME=0.8
VOLUME ?= 0.6
wav: render_wav
	./render_wav $(VOLUME) chime.wav

clean:
	rm -f test_press_detector test_chime_synth render_wav
