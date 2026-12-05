# Host harness: the firmware's own HTML parser (Gumbo + gumbo-query) and ASCII
# sanitizer, answering the same selectors parcel sends, against saved pages.
#   make            build ./q
#   make check      run parcel's selectors against ../fixtures
FIRMWARE ?= ../../../fujinet-firmware
G  = $(FIRMWARE)/components/gumbo
GQ = $(FIRMWARE)/components/gumbo-query
FT = $(FIRMWARE)/lib/fntext
OBJ = obj

q: q.cpp $(wildcard $(GQ)/*.cpp) $(FT)/fn_sanitize.cpp | $(OBJ)/.gumbo
	c++ -std=c++17 -O1 -w -I$(G) -I$(GQ) -I$(FT) q.cpp $(GQ)/*.cpp $(FT)/fn_sanitize.cpp $(OBJ)/*.o -o $@

$(OBJ)/.gumbo: $(wildcard $(G)/*.c)
	mkdir -p $(OBJ) && cd $(OBJ) && cc -O1 -w -c $(addprefix $(CURDIR)/,$(wildcard $(G)/*.c))
	touch $@

SEL = "h1 strong" "\#tracking-waiting" ".by-courier a" \
      ".extra dt" ".extra dd" \
      "ul.checkpoints > li:nth-child(1) i@class" \
      "ul.checkpoints > li:nth-child(1) time@datetime" \
      "ul.checkpoints > li:nth-child(1) strong" "ul.checkpoints > li:nth-child(1) em"

check: q
	for f in ../fixtures/*.html; do echo "##### $$f"; ./q $$f $(SEL); done

clean:
	rm -rf $(OBJ) q
.PHONY: check clean
