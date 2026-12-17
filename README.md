Install dependencies
```
sudo apt update
sudo apt install -y \
  build-essential \
  cmake \
  libprotobuf-dev \
  protobuf-compiler \
  libssl-dev \
  libsqlite3-dev
```

Build server:
```
cd server
cmake -S . -B build
cmake --build build
```

Run server: `./build/masterServer [tcp-port]`
