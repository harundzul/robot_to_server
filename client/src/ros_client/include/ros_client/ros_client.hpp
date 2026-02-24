#pragma once

#include <ros_client/grpc_client.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <sensor_msgs/msg/point_cloud2.hpp>
#include <sensor_msgs/msg/nav_sat_fix.hpp>
#include <nav_msgs/msg/odometry.hpp>
#include <geometry_msgs/msg/twist_with_covariance_stamped.hpp>

class SensorSubscriberNode : public rclcpp::Node 
{
public:
    explicit SensorSubscriberNode(const rclcpp::NodeOptions & options);
    ~SensorSubscriberNode();

private:
    void imu_callback(const sensor_msgs::msg::Imu::SharedPtr msg);
    void velodyne_callback(const sensor_msgs::msg::PointCloud2::SharedPtr msg);
    void navsat_fix_callback(const sensor_msgs::msg::NavSatFix::SharedPtr msg, const std::string& sensor_id);
    void odometry_callback(const nav_msgs::msg::Odometry::SharedPtr msg);
    void twist_callback(const geometry_msgs::msg::TwistWithCovarianceStamped::SharedPtr msg);

    rclcpp::Subscription<sensor_msgs::msg::Imu>::SharedPtr imu_sub_;
    rclcpp::Subscription<sensor_msgs::msg::PointCloud2>::SharedPtr velodyne_sub_;
    rclcpp::Subscription<sensor_msgs::msg::NavSatFix>::SharedPtr navsat_fix_sub_;
    rclcpp::Subscription<sensor_msgs::msg::NavSatFix>::SharedPtr ublox_fix_sub_;
    rclcpp::Subscription<nav_msgs::msg::Odometry>::SharedPtr odom_sub_;
    rclcpp::Subscription<geometry_msgs::msg::TwistWithCovarianceStamped>::SharedPtr twist_sub_;

    std::shared_ptr<grpcClient> grpc_client_;
};