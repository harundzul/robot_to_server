#pragma once

#include <grpcpp/grpcpp.h>
#include <rclcpp/rclcpp.hpp>
#include <atomic>
#include <thread>
#include "my_service.grpc.pb.h"

class grpcServer final 
{
public:
    grpcServer(rclcpp::Logger logger);
    ~grpcServer();

    void Run(uint16_t port);
    void Shutdown();

private:
    void HandleRpcs();

    std::unique_ptr<grpc::ServerCompletionQueue> cq_;
    ros_stream::Stream::AsyncService service_;
    std::unique_ptr<grpc::Server> server_;
    rclcpp::Logger logger_;

    std::thread server_thread_;
    std::atomic<bool> shutting_down_{false};
};