# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project overview

This is a ROS 2 Galactic workspace for porting a Hikvision network camera SDK into ROS 2 and integrating it with CyberDog2 inspection behavior.

The workspace contains three ROS packages:

- `hk_interfaces` (`ament_cmake`): defines the shared ROS interface contract. `HkCamSrv.srv` carries PTZ commands, preset IDs, JPEG capture requests, and response status; `HkCamMsg.msg` is currently a small mode/OD flag message.
- `hk_cam` (`ament_cmake`, C++): wraps the Hikvision HCNetSDK/PlayM4 native libraries. It logs into the camera, receives the live stream, exposes the `PtzControl` service, publishes decoded camera frames on `hk_img`, and captures JPEG files on request.
- `hk_cam_slave` (`ament_python`, Python): CyberDog2 orchestration node. It subscribes to speech recognition text, talks through CyberDog audio/grpc helpers, calls `PtzControl`, navigates to mapped labels, triggers preset moves and image capture, and can transfer saved pictures over a TCP socket.

## Build, test, and run commands

Run commands from the workspace root after sourcing the ROS 2 Galactic environment in the shell that executes them.

```bash
# Build the whole workspace
colcon build

# Build selected packages while iterating
colcon build --packages-select hk_interfaces
colcon build --packages-select hk_cam
colcon build --packages-select hk_cam_slave

# Build packages that depend on changed interfaces
colcon build --packages-up-to hk_cam hk_cam_slave

# Source the overlay after building
source install/setup.bash

# Run all tests
colcon test
colcon test-result --verbose

# Run tests for one package
colcon test --packages-select hk_cam_slave
colcon test-result --verbose --all

# Run one Python lint/test file directly
python3 -m pytest src/hk_cam_slave/test/test_flake8.py
python3 -m pytest src/hk_cam_slave/test/test_pep257.py
python3 -m pytest src/hk_cam_slave/test/test_copyright.py

# Run the camera SDK node and the CyberDog orchestration node
ros2 run hk_cam hk_cam
ros2 run hk_cam_slave hk_cam_slave

# Inspect the main runtime interfaces
ros2 service type /PtzControl
ros2 interface show hk_interfaces/srv/HkCamSrv
ros2 topic echo /hk_img
```

The C++ packages use `ament_lint_auto` when `BUILD_TESTING` is enabled. The Python package includes generated ROS package lint tests for flake8, pep257, and copyright.

## External/runtime dependencies

- ROS 2 Galactic with `colcon`, `rclcpp`, `rclpy`, `sensor_msgs`, `std_msgs`, `std_srvs`, and generated interface support.
- OpenCV is required by `hk_cam` and used to decode JPEG frames before publishing `sensor_msgs/Image`.
- Hikvision native SDK libraries are vendored under `src/hk_cam/hk_lib/`. `CMakeLists.txt` chooses `hk_lib/linux64` for `x86_64` Linux and `hk_lib/linux` for `aarch64`/Jetson-style Linux, then installs those libraries into the workspace `lib/` directory.
- `hk_cam_slave` imports CyberDog-specific packages such as `protocol.srv.AudioExecute`, `protocol.msg.AudioPlayExtend`, generated `cyberdog_app_pb2*`, `grpc`, and `cv_bridge`. It also expects CyberDog filesystem paths such as `/SDCARD/picture`, `/SDCARD/workspace/cyberdog2_ros2_galactic/...`, `/SDCARD/ip.text`, and `/home/mi/mapping`.

## Interface and data flow

1. `hk_cam` starts HCNetSDK/PlayM4, logs into the configured Hikvision camera, and opens a real-time stream.
2. The PlayM4 callback feeds stream data into the decoder. When image publishing is enabled through the service request's `thread_flag`, `HK_Node::publish_loop()` repeatedly calls `hk_show2()` to extract a JPEG frame, decode it with OpenCV, and publish it as `sensor_msgs/msg/Image` on `hk_img`.
3. `hk_cam` provides the `PtzControl` service using `hk_interfaces/srv/HkCamSrv`:
   - `get_pic` captures a JPEG using `get_pic_name` as the destination path.
   - `mode` values `11`-`14` and `21`-`24` map to Hikvision zoom/focus/tilt/pan PTZ controls.
   - `mode == 39` sends a preset command using `point_id`.
   - `thread_flag` controls the image publishing loop.
4. `hk_cam_slave` listens for CyberDog ASR text on the configured `mi_node` namespace. Inspection commands start a worker thread that reads mapping labels, sends navigation goals over gRPC, calls camera presets, waits for movement, and requests photo capture through `PtzControl`.
5. Captured images are saved under the configured picture path and may be served to an upper computer through the socket transfer path triggered by voice commands containing image-transfer keywords.

## Important implementation notes

- There are no launch files in this repository; start nodes with `ros2 run` or add launch files when multi-node startup needs to be repeatable.
- Camera connection details are currently hard-coded in `src/hk_cam/src/hk_class.cpp` (`NET_DVR_Login_V30`). Treat camera IP/port/user/password changes as runtime configuration work, not interface changes.
- The README notes that if the gRPC version changes, regenerate Python stubs from `cyberdog_app.proto`, for example:

  ```bash
  python3 -c "import grpc; print(grpc.__version__)"
  python3 -m grpc_tools.protoc -I. --python_out=. --grpc_python_out=. ./cyberdog_app.proto
  ```

  Run that from the directory containing `cyberdog_app.proto` (`src/hk_cam_slave/hk_cam_slave/`) unless paths are adjusted.
- `hk_cam` has duplicated SDK headers under `hk_lib/include/` and `include/lib_include/`; the active CMake include path is `hk_lib/include/` plus package includes.
- When changing `HkCamSrv.srv` or `HkCamMsg.msg`, rebuild `hk_interfaces` and dependent packages, then source the overlay before running nodes.
