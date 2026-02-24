# Technical Assignment

This repository implements a high-performance communication bridge between a ROS 2 environment and a remote server. It features a ROS 2 node that reads data from a provided rosbag and streams it to a gRPC server.

- Youtube Link: [ROS2 + gRPC](https://youtu.be/-OMFHO7QaqI)

## Dataset(Rosbag)

The project utilizes the following recording:
- Bag Name: HK-Data20190317_0.db3

- Download Link: [Download via Dropbox](https://www.dropbox.com/scl/fo/zrsmoddbq96t4go1wbxwp/AJw_DGVXng06DmLx9j9iQMs?rlkey=rk11n8tt62ejbg8mbixrm6quz&e=1&st=j7sy3izj&dl=0)

## Architecture & Design Choices

The system is designed to handle the high-frequency data streams typical of robotic systems (LiDAR, IMU, etc.) by bridging the ROS 2 ecosystem with a decoupled gRPC server.

### Communication: gRPC & Protobuf

I chose gRPC over traditional REST or WebSockets for several reasons:

- Binary Serialization: Protobuf offers a significantly smaller payload size than JSON, which is critical for high-bandwidth sensor data.

- HTTP/2 Efficiency: Leveraging multiplexing and header compression reduces latency during continuous streaming.

- Strong Typing: Using .proto files ensures that the data schema remains consistent between the ROS 2 Client (C++/Python) and the Mission Control Server.

### Implementation Strategy

- Environment: Built on ROS 2 Jazzy (LTS) to ensure compatibility with the latest long-term support features.

- Concurrency: The gRPC client is implemented using an asynchronous pattern to ensure that the ROS 2 spinning thread is not blocked by network I/O.

- Modularity: The Protobuf definitions are kept in a separate directory (/protos), allowing for easy updates to the interface without refactoring the core logic.

### Data Flow

This diagram illustrates the data flow when both the client and server are running in separate Docker containers.

```mermaid
    graph LR
        subgraph ClientContainer[Client Container]
            Bag[ros2 bag play] --> Node[ros client node]
            Node --> Client[gRPC client stub]
        end
        
        subgraph ServerContainer[Server Container]
            Server[gRPC server] --> Logic[ros server node]
        end

        Client -- Protobuf over HTTP/2 --> Server
```

## Implementation Details

- ROS 2 Node: Subscribes to the specific topics within the HK-Data bag and maps the ROS messages to Protobuf messages.

- Error Handling: Implemented retry logic for the gRPC channel to handle transient network drops between the robot and the server.

## Getting Started

Follow these steps to build and run the project. The process involves using two terminals connected to the same Docker container *(client side)*. One terminal connected to different Docker container *(server side)*.

### 1. Build the Docker Image
From your project's root directory, run:

#### Client Side
```bash
docker build -f docker/ros_client.Dockerfile -t ros2-client-dev:latest .
```

#### Server Side
```bash
docker build -f docker/ros_server.Dockerfile -t ros2-server-dev:latest .
```

### 2. Run docker container (client)

```bash
docker run --rm -it `
-v "${PWD}:/home/harun/robot_to_server" `
ros2-client-dev
```

### 3. Run docker container (server)

```bash
docker run --rm -it `
-v "${PWD}:/home/harun/robot_to_server" `
ros2-server-dev
```

### 4. To run ros_client package, first build the ros package using the following command.

```bash
colcon build --symlink-install
```

### 5. Run the server package in server container.

```bash
ros2 run ros_server ros_server_node
```
### 6. Run the client package in client container.

```bash
ros2 run ros_client ros_client_node --ros-args -p grpc_server:="<docker_container_ip>:50051"
```

### 7. Run another terminal (rosbag play) on same docker container id as client container, to check existing docker use *docker ps*

```bash
docker exec -it <container_id> /bin/bash
```

### 8. Copy the downloaded bag and placed inside the working directory.

```text
robot_to_server/
├── client/
├── HK-Data20190317/          <---- copy the whole downloaded file like this.
│   └── HK-Data20190317_0.db3
├── docker/
├── server/
└── README.md
```

### 9. Run rosbag play

```bash
cd ..
cd HK-Data20190317
ros2 bag play HK-Data20190317_0.db3
```