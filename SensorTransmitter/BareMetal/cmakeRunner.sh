rm -rf build

cmake -S . -B build -G Ninja \
  -DPICO_BOARD=pico2 \
  -DPICO_SDK_PATH=/Users/geraldfreislich/pico-sdk

cmake --build build