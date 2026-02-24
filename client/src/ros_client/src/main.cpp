#include <ros_client/ros_client.hpp>
#include <rclcpp/rclcpp.hpp>

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  // The SensorSubscriberNode's constructor handles all setup, and its
  // destructor handles all teardown.
  rclcpp::spin(std::make_shared<SensorSubscriberNode>(rclcpp::NodeOptions()));

  rclcpp::shutdown();
  return 0;
}