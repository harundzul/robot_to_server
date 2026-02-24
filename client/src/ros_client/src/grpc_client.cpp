#include <ros_client/grpc_client.hpp>
#include <chrono>

// Define tags for the completion queue events.
static void* const kStartTag = (void*)1;
static void* const kWriteTag = (void*)2;
static void* const kWritesDoneTag = (void*)3;
static void* const kFinishTag = (void*)4;

grpcClient::grpcClient(std::shared_ptr<grpc::Channel> channel, rclcpp::Logger logger) : stub_(ros_stream::Stream::NewStub(channel)), logger_(logger)
{
    cq_thread_ = std::thread(&grpcClient::AsyncCompleteRpc, this);
}

grpcClient::~grpcClient() 
{
    if (!shutting_down_) 
    {
        RCLCPP_WARN(logger_, "gRPC client being destroyed without explicit shutdown. Forcing shutdown.");
        Shutdown();
    }
}

void grpcClient::Shutdown()
{
    if (shutting_down_.exchange(true)) 
    {
        return; // Already shutting down
    }

    RCLCPP_INFO(logger_, "Shutting down gRPC client.");
    {
        std::unique_lock<std::mutex> lock(stream_mutex_);
        finish_requested_ = true;

        if (stream_state_ == StreamState::kActive && stream_writer_) 
        {
            RCLCPP_INFO(logger_, "Requesting WritesDone before CQ shutdown.");
            stream_state_ = StreamState::kFinishing;
            stream_writer_->WritesDone(kWritesDoneTag);
        }

        stream_cv_.wait_for(lock, std::chrono::seconds(2), [this]() 
        {
            return stream_state_ == StreamState::kIdle || !stream_writer_;
        });

        cq_shutdown_started_ = true;
    }

    cq_.Shutdown();
    if (cq_thread_.joinable()) 
    {
        cq_thread_.join();
    }
    RCLCPP_INFO(logger_, "gRPC client shut down.");
}

void grpcClient::StartStream() 
{
    // This method must be called with stream_mutex_ locked.
    if (shutting_down_) 
    {
        return;
    }

    RCLCPP_INFO(logger_, "Attempting to start a new gRPC stream.");
    stream_state_ = StreamState::kConnecting;
    write_in_flight_ = false;
    stream_summary_.Clear();
    stream_status_ = grpc::Status();
    stream_context_ = std::make_unique<grpc::ClientContext>();
    stream_writer_ = stub_->AsyncStreamSensorData(stream_context_.get(), &stream_summary_, &cq_, kStartTag);
}

void grpcClient::SendSensorData(const ros_stream::SensorDataRequest & request)
{
    if (shutting_down_) 
    {
        return;
    }

    std::lock_guard<std::mutex> lock(stream_mutex_);
    pending_requests_.push_back(request);

    if (stream_state_ == StreamState::kIdle) 
    {
        StartStream();
    } 
    
    else if (stream_state_ == StreamState::kActive) 
    {
        TrySendNextLocked();
    } 
    
    else 
    { // kConnecting or kFinishing
        RCLCPP_INFO(logger_, "gRPC stream not ready yet, queued sensor data. Current state: %d", static_cast<int>(stream_state_));
    }
}

void grpcClient::FinishStream()
{
    std::lock_guard<std::mutex> lock(stream_mutex_);
    if (stream_state_ == StreamState::kActive) 
    {
        RCLCPP_INFO(logger_, "Requesting to finish gRPC stream.");
        finish_requested_ = true;
        stream_state_ = StreamState::kFinishing;
        stream_writer_->WritesDone(kWritesDoneTag);
    }
}

void grpcClient::AsyncCompleteRpc() 
{
    void* got_tag;
    bool ok = false;

    // cq_.Next() returns false when cq_.Shutdown() is called.
    while (cq_.Next(&got_tag, &ok)) 
    {
        std::lock_guard<std::mutex> lock(stream_mutex_);

        // If ok is false, the operation failed. This can happen if the channel is broken.
        if (!ok) 
        {
            RCLCPP_ERROR(logger_, "gRPC operation failed for tag %p. Stream is broken.", got_tag);
            if (stream_state_ != StreamState::kIdle) 
            {
                RCLCPP_INFO(logger_, "Resetting stream to allow for reconnection attempt.");
                ResetStreamLocked();
            }
            continue;
        }

        // From here, ok is true, meaning the async operation itself completed.
        if (got_tag == kStartTag) 
        {
            RCLCPP_INFO(logger_, "gRPC client stream started successfully.");
            stream_state_ = StreamState::kActive;
            if (finish_requested_) 
            {
                stream_state_ = StreamState::kFinishing;
                stream_writer_->WritesDone(kWritesDoneTag);
            } 
            else 
            {
                TrySendNextLocked();
            }
        } 
        
        else if (got_tag == kWriteTag) 
        {
            RCLCPP_DEBUG(logger_, "gRPC stream write successful.");
            if (!pending_requests_.empty()) 
            {
                pending_requests_.pop_front();
            }
            write_in_flight_ = false;
            TrySendNextLocked();
        } 
        
        else if (got_tag == kWritesDoneTag) 
        {
            RCLCPP_INFO(logger_, "gRPC stream writes done acknowledged by server. Finishing stream.");
            // Now we can call Finish to get the final status from the server.
            if (stream_writer_ && !cq_shutdown_started_) 
            {
                stream_writer_->Finish(&stream_status_, kFinishTag);
            } 
            else 
            {
                ResetStreamLocked();
            }
        } 
        
        else if (got_tag == kFinishTag) 
        {
            // The RPC is really finished. Check the final status.
            if (stream_status_.ok()) 
            {
                RCLCPP_INFO(logger_, "gRPC stream finished successfully. Server reply: %s", stream_summary_.summary_message().c_str());
            } 
            else 
            {
                RCLCPP_ERROR(logger_, "gRPC stream finish failed: (%d) %s", stream_status_.error_code(), stream_status_.error_message().c_str());
            }
            // Reset for a potential new stream on the next SendSensorData call.
            ResetStreamLocked();
        } 
        
        else 
        {
            RCLCPP_WARN(logger_, "gRPC received unknown tag.");
        }
    }
}

void grpcClient::TrySendNextLocked()
{
    if (stream_state_ != StreamState::kActive || write_in_flight_ || pending_requests_.empty() || !stream_writer_) 
    {
        return;
    }

    write_in_flight_ = true;
    stream_writer_->Write(pending_requests_.front(), kWriteTag);
}

void grpcClient::ResetStreamLocked()
{
    stream_state_ = StreamState::kIdle;
    write_in_flight_ = false;
    stream_writer_.reset();
    stream_context_.reset();
    pending_requests_.clear();
    finish_requested_ = false;
    stream_cv_.notify_all();
}