# 海康威视网络摄像机 ROS 2 工作空间

本仓库是一个 ROS 2 Galactic 工作空间，用于将海康威视 DS-2CD3646FWD-LPTZ(2.7-12mm) 4MP PTZ 网络摄像机 SDK 接入 ROS 2，并与 CyberDog2 的语音、导航、拍照巡检流程集成。

## 功能概览

- 通过海康 HCNetSDK/PlayM4 登录网络摄像机并拉取实时码流。
- 将摄像机图像解码后发布为 ROS 2 `sensor_msgs/msg/Image` 话题。
- 提供 PTZ 控制、预置点调用、JPEG 抓拍等 ROS 2 service 接口。
- 通过 Python 节点接入 CyberDog2 语音识别、语音播报、导航 gRPC 指令和图片传输流程。
- 支持按地图标签进行定点巡检：导航到目标点、调用摄像机预置点、拍照保存。

## 代码结构

```text
src/
├── hk_interfaces/      # ROS 2 msg/srv 接口定义
├── hk_cam/             # C++ 摄像机 SDK 封装节点
└── hk_cam_slave/       # Python CyberDog2 巡检编排节点
```

### `hk_interfaces`

`ament_cmake` 接口包，定义摄像机相关 ROS 2 接口：

- `msg/HkCamMsg.msg`：简单模式/开关状态消息。
- `srv/HkCamSrv.srv`：PTZ 控制、预置点、抓拍、图像发布线程控制等请求，以及执行结果响应。

### `hk_cam`

`ament_cmake` C++ 包，负责直接对接海康摄像机 SDK：

- 启动时初始化 HCNetSDK/PlayM4。
- 登录摄像机并打开实时预览流。
- 提供 `PtzControl` service。
- 按需将解码后的图像发布到 `hk_img` 话题。
- 按 service 请求调用 SDK 抓拍 JPEG 图片。

海康 SDK 头文件和库文件位于 `src/hk_cam/hk_lib/`。构建时会根据平台架构选择库目录：

- `x86_64` Linux：`hk_lib/linux64/`
- `aarch64` Linux：`hk_lib/linux/`

### `hk_cam_slave`

`ament_python` Python 包，负责 CyberDog2 侧业务流程：

- 订阅语音识别文本话题。
- 通过 CyberDog2 音频接口播报状态。
- 通过 gRPC 下发导航目标。
- 调用 `PtzControl` 控制摄像机预置点和拍照。
- 从 `/home/mi/mapping` 读取地图标签信息。
- 将图片保存到 `/SDCARD/picture`，并可通过 TCP socket 传输图片。

## 主要 ROS 2 接口

### Service：`PtzControl`

类型：`hk_interfaces/srv/HkCamSrv`

请求字段：

```text
uint8 mode
uint8 on_off
uint16 point_id
uint8 thread_flag
uint8 pic_num
uint8 get_pic
string get_pic_name
string picname
```

响应字段：

```text
bool success
uint8 errcode
string errtext
```

常用语义：

- `get_pic != 0`：调用 SDK 抓拍，图片保存到 `get_pic_name` 指定路径。
- `mode == 39`：调用摄像机预置点，预置点编号来自 `point_id`。
- `mode` 为 `11`-`14`、`21`-`24`：对应 SDK 中的变焦、聚焦、俯仰、左右 PTZ 控制。
- `thread_flag`：控制 `hk_cam` 是否循环发布 `hk_img` 图像。

### Topic：`hk_img`

类型：`sensor_msgs/msg/Image`

`hk_cam` 在图像发布线程开启后，将摄像机实时画面解码为 `bgr8` 图像并发布到该话题。

## 环境依赖

- ROS 2 Galactic
- `colcon`
- OpenCV
- 海康威视 HCNetSDK/PlayM4 Linux 动态库
- Python 依赖：`rclpy`、`grpc`、`cv_bridge`、`numpy`、`opencv-python` 等
- CyberDog2 相关接口包：`protocol`、音频服务/消息、gRPC 证书和 `cyberdog_app.proto` 生成文件

> 注意：`hk_cam_slave` 中包含 CyberDog2 设备路径和节点命名空间，例如 `/SDCARD/picture`、`/SDCARD/workspace/cyberdog2_ros2_galactic/...`、`/home/mi/mapping`、`/mi_desktop_48_b0_2d_7b_02_9c/`。在不同设备或环境中使用时需要按实际情况调整。

## 构建

在工作空间根目录执行：

```bash
source /opt/ros/galactic/setup.bash
colcon build
source install/setup.bash
```

只构建某个包：

```bash
colcon build --packages-select hk_interfaces
colcon build --packages-select hk_cam
colcon build --packages-select hk_cam_slave
```

修改接口后，建议重新构建接口包和依赖包：

```bash
colcon build --packages-up-to hk_cam hk_cam_slave
source install/setup.bash
```

## 运行

先启动摄像机 SDK 节点：

```bash
source install/setup.bash
ros2 run hk_cam hk_cam
```

再启动 CyberDog2 巡检编排节点：

```bash
source install/setup.bash
ros2 run hk_cam_slave hk_cam_slave
```

常用调试命令：

```bash
ros2 interface show hk_interfaces/srv/HkCamSrv
ros2 service type /PtzControl
ros2 topic echo /hk_img
ros2 topic info /hk_img
```

## 测试

运行全部测试：

```bash
colcon test
colcon test-result --verbose
```

只运行 `hk_cam_slave` 测试：

```bash
colcon test --packages-select hk_cam_slave
colcon test-result --verbose --all
```

直接运行单个 Python lint 测试：

```bash
python3 -m pytest src/hk_cam_slave/test/test_flake8.py
python3 -m pytest src/hk_cam_slave/test/test_pep257.py
python3 -m pytest src/hk_cam_slave/test/test_copyright.py
```

## gRPC 代码生成

如果更换 `grpc` / `grpcio-tools` 版本，或修改 `cyberdog_app.proto`，需要重新生成 Python gRPC 文件。

查看当前 gRPC 版本：

```bash
python3 -c "import grpc; print(grpc.__version__)"
```

在 `src/hk_cam_slave/hk_cam_slave/` 目录下执行：

```bash
python3 -m grpc_tools.protoc -I. --python_out=. --grpc_python_out=. ./cyberdog_app.proto
```

## 配置注意事项

当前部分运行参数写在代码中，部署前请检查：

- 摄像机 IP、端口、用户名和密码：`src/hk_cam/src/hk_class.cpp` 中的 `NET_DVR_Login_V30(...)`。
- CyberDog2 命名空间：`src/hk_cam_slave/hk_cam_slave/hk_cam_slave.py` 和 `my_Lib.py` 中的 `mi_node`。
- gRPC 证书路径：`hk_cam_slave.py` 中创建 `my_Lib.Client(...)` 的参数。
- 图片保存路径：默认 `/SDCARD/picture`。
- 地图标签路径：默认 `/home/mi/mapping`。
- 图片传输 IP 文件：默认 `/SDCARD/ip.text`。

## 巡检流程简述

1. `hk_cam` 登录摄像机并等待 service 请求。
2. `hk_cam_slave` 收到包含“开始”或“巡检”的语音文本后启动巡检线程。
3. Python 节点读取地图标签 JSON，逐个生成导航目标并通过 gRPC 发送给 CyberDog2。
4. 到达目标点附近后调用摄像机预置点。
5. 等待云台移动稳定后调用 `PtzControl` 抓拍。
6. 图片保存到配置目录。
7. 所有目标完成后发送结束状态并播报。
