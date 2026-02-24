#include <ros_server/grpc_server.hpp>
#include <ros_server/stream_call.hpp>
#include <chrono>
#include <string>

grpcServer::grpcServer(rclcpp::Logger logger) : logger_(logger) {}

grpcServer::~grpcServer() 
{
    if (!shutting_down_) 
    {
        RCLCPP_WARN(logger_, "gRPC server being destroyed without explicit shutdown. Forcing shutdown.");
        Shutdown();
    }
}

void grpcServer::Shutdown() 
{
    if (shutting_down_.exchange(true)) 
    {
        return;
    }

    RCLCPP_INFO(logger_, "Shutting down gRPC server.");

    if (server_) 
    {
        server_->Shutdown(std::chrono::system_clock::now() + std::chrono::seconds(1));
    }

    if (cq_) 
    {
        cq_->Shutdown();
    }

    if (server_thread_.joinable()) 
    {
        server_thread_.join();
    }

    RCLCPP_INFO(logger_, "gRPC server shut down.");
}

void grpcServer::Run(uint16_t port) 
{
    std::string server_address = "0.0.0.0:" + std::to_string(port);
    grpc::ServerBuilder builder;
    builder.AddListeningPort(server_address, grpc::InsecureServerCredentials());
    builder.RegisterService(&service_);
    cq_ = builder.AddCompletionQueue();
    server_ = builder.BuildAndStart();
    RCLCPP_INFO(logger_, "Server listening on %s", server_address.c_str());

    server_thread_ = std::thread(&grpcServer::HandleRpcs, this);
}

void grpcServer::HandleRpcs() 
{
    new StreamCall(&service_, cq_.get(), logger_);
    void* tag;
    bool ok;

    while (cq_->Next(&tag, &ok)) 
    {
        static_cast<StreamCall*>(tag)->Proceed(ok);
    }

    RCLCPP_INFO(logger_, "gRPC completion queue shut down.");
}
