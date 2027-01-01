# Development image

```sh
./build.sh                      # or build.ps1
docker run --rm -ti -v /path/to/iocod:/usr/src/iocod iocod/builder.24_04
```

Then, in the container:

```sh
cmake -G Ninja -S . -B build-container -DCMAKE_BUILD_TYPE=Release
cmake --build build-container
```

The [sandbox](../sandbox/README.md) uses this image to compile what it runs.
