CXX = g++
CXXFLAGS_STL = -std=c++17 -O2 -Wall -Wextra
CXXFLAGS_NOSTL = -std=c++17 -O2 -Wall -Wextra -fno-exceptions

all: tokenizer stemmer indexer search

tokenizer: tokenizer.cpp
	$(CXX) $(CXXFLAGS_STL) -o tokenizer tokenizer.cpp

stemmer: stemmer.cpp
	$(CXX) $(CXXFLAGS_NOSTL) -o stemmer stemmer.cpp

indexer: indexer.cpp common.h
	$(CXX) $(CXXFLAGS_NOSTL) -o indexer indexer.cpp

search: search.cpp common.h
	$(CXX) $(CXXFLAGS_NOSTL) -o search search.cpp

clean:
	rm -f tokenizer stemmer indexer search

.PHONY: all clean
