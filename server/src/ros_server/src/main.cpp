#include <rclcpp/rclcpp.hpp>
#include <ros_server/grpc_server.hpp>

int main(int argc, char** argv) 
{
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("ros_server_node");

    // Declare and get the port parameter
    node->declare_parameter<int>("grpc_port", 50051);
    int port_param = node->get_parameter("grpc_port").as_int();
    
    if (port_param <= 0 || port_param > 65535) 
    {
        RCLCPP_FATAL(node->get_logger(), "Invalid port number: %d", port_param);
        return 1;
    }
    uint16_t server_port = static_cast<uint16_t>(port_param);

    RCLCPP_INFO(node->get_logger(), "Starting gRPC server on port %u", server_port);

    grpcServer server(node->get_logger());
    server.Run(server_port);

    rclcpp::spin(node);

    RCLCPP_INFO(node->get_logger(), "ROS spinning stopped. Shutting down server.");
    server.Shutdown();
    rclcpp::shutdown();

    return 0;
}