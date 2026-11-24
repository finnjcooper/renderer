clean:
    cmake -E remove_directory build

generate:
    emcmake cmake -S . -B build -GNinja

build:
    cmake --build build -j 6

run:
    python -m http.server 8000 -d build
