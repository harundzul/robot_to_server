#pragma once

#include <grpcpp/grpcpp.h>
#include <rclcpp/rclcpp.hpp>
#include "my_service.grpc.pb.h"

enum CallStatus 
{ 
    CREATE, 
    PROCESS, 
    READ, 
    FINISH 
};

class StreamCall 
{
public:
    StreamCall(ros_stream::Stream::AsyncService* service, grpc::ServerCompletionQueue* cq, rclcpp::Logger logger);

    void Proceed(bool ok = true);

private:
    void PrintSensorData(const ros_stream::SensorDataRequest& request);

    ros_stream::Stream::AsyncService* service_;
    grpc::ServerCompletionQueue* cq_;
    grpc::ServerContext ctx_;
    rclcpp::Logger logger_;

    ros_stream::SensorDataRequest request_;
    ros_stream::StreamSummary summary_;
    grpc::ServerAsyncReader<ros_stream::StreamSummary, ros_stream::SensorDataRequest> reader_;

    CallStatus status_;
    int points_received_ = 0;
};