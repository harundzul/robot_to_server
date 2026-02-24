#pragma once

#include "my_service.grpc.pb.h"
#include <grpcpp/grpcpp.h>
#include <rclcpp/logging.hpp>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <atomic>
#include <deque>
#include <condition_variable>

enum class StreamState 
{ 
    kIdle, 
    kConnecting, 
    kActive, 
    kFinishing 
};

class grpcClient 
{
public:
    explicit grpcClient(std::shared_ptr<grpc::Channel> channel, rclcpp::Logger logger);
    ~grpcClient();

    void SendSensorData(const ros_stream::SensorDataRequest & request);
    void FinishStream();
    void Shutdown();

private:
    void StartStream();
    void AsyncCompleteRpc();
    void TrySendNextLocked();
    void ResetStreamLocked();

    std::unique_ptr<ros_stream::Stream::Stub> stub_;
    rclcpp::Logger logger_;

    grpc::CompletionQueue cq_;
    std::thread cq_thread_;
    std::atomic<bool> shutting_down_{false};

    // State for the current stream, protected by the mutex
    std::mutex stream_mutex_;
    std::unique_ptr<grpc::ClientContext> stream_context_;
    ros_stream::StreamSummary stream_summary_;
    std::unique_ptr<grpc::ClientAsyncWriter<ros_stream::SensorDataRequest>> stream_writer_;
    grpc::Status stream_status_;
    
    StreamState stream_state_{StreamState::kIdle};

    std::deque<ros_stream::SensorDataRequest> pending_requests_;
    bool write_in_flight_{false};
    std::condition_variable stream_cv_;
    bool finish_requested_{false};
    bool cq_shutdown_started_{false};
};