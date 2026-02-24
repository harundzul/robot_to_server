#include <ros_client/ros_client.hpp>
#include "my_service.pb.h"
#include <grpcpp/grpcpp.h>

SensorSubscriberNode::SensorSubscriberNode(const rclcpp::NodeOptions & options): Node("sensor_subscriber_node", options) 
{
    this->declare_parameter<std::string>("grpc_server", "172.17.0.1:50051");
    std::string server_addr = this->get_parameter("grpc_server").as_string();
    RCLCPP_INFO(this->get_logger(), "Connecting to gRPC server at %s", server_addr.c_str());

    auto channel = grpc::CreateChannel(server_addr, grpc::InsecureChannelCredentials());
    grpc_client_ = std::make_shared<grpcClient>(channel, this->get_logger());

    // --- Setup Subscribers ---
    imu_sub_ = this->create_subscription<sensor_msgs::msg::Imu>(
        "/imu/data", 10, 
        std::bind(&SensorSubscriberNode::imu_callback, this, std::placeholders::_1));

    velodyne_sub_ = this->create_subscription<sensor_msgs::msg::PointCloud2>(
        "/velodyne_points_0", 10,
        std::bind(&SensorSubscriberNode::velodyne_callback, this, std::placeholders::_1));

    navsat_fix_sub_ = this->create_subscription<sensor_msgs::msg::NavSatFix>("/navsat/fix", 10,
        [this](const sensor_msgs::msg::NavSatFix::SharedPtr msg) {
            this->navsat_fix_callback(msg, "navsat_fix");
        });

    ublox_fix_sub_ = this->create_subscription<sensor_msgs::msg::NavSatFix>("/ublox_gps_node/fix", 10,
        [this](const sensor_msgs::msg::NavSatFix::SharedPtr msg) {
            this->navsat_fix_callback(msg, "ublox_fix");
        });

    odom_sub_ = this->create_subscription<nav_msgs::msg::Odometry>(
        "/navsat/odom", 10, 
        std::bind(&SensorSubscriberNode::odometry_callback, this, std::placeholders::_1));

    twist_sub_ = this->create_subscription<geometry_msgs::msg::TwistWithCovarianceStamped>(
        "/ublox_gps_node/fix_velocity", 10, 
        std::bind(&SensorSubscriberNode::twist_callback, this, std::placeholders::_1));

    RCLCPP_INFO(this->get_logger(), "Sensor subscribers created for:");
    RCLCPP_INFO(this->get_logger(), "  - /imu/data");
    RCLCPP_INFO(this->get_logger(), "  - /velodyne_points_0");
    RCLCPP_INFO(this->get_logger(), "  - /navsat/fix & /ublox_gps_node/fix");
    RCLCPP_INFO(this->get_logger(), "  - /navsat/odom & /ublox_gps_node/fix_velocity");
    RCLCPP_INFO(this->get_logger(), "Node setup complete. The gRPC stream will start on the first received sensor message.");
}

SensorSubscriberNode::~SensorSubscriberNode() 
{
    RCLCPP_INFO(this->get_logger(), "Node shutting down. Finishing gRPC stream.");
    if (grpc_client_)
    {
        grpc_client_->FinishStream();
    }
}

void SensorSubscriberNode::imu_callback(const sensor_msgs::msg::Imu::SharedPtr msg)
{
    RCLCPP_DEBUG(this->get_logger(), "Received IMU data, preparing to stream.");

    ros_stream::SensorDataRequest request;
    request.set_sensor_id("imu_0");
    request.set_timestamp_sec(msg->header.stamp.sec);
    request.set_timestamp_nanosec(msg->header.stamp.nanosec);

    auto * imu_data = request.mutable_imu_data();
    imu_data->set_orientation_x(msg->orientation.x);
    imu_data->set_orientation_y(msg->orientation.y);
    imu_data->set_orientation_z(msg->orientation.z);
    imu_data->set_orientation_w(msg->orientation.w);
    for(double val : msg->orientation_covariance) 
    {
        imu_data->add_orientation_covariance(val);
    }
    imu_data->set_angular_velocity_x(msg->angular_velocity.x);
    imu_data->set_angular_velocity_y(msg->angular_velocity.y);
    imu_data->set_angular_velocity_z(msg->angular_velocity.z);
    for(double val : msg->angular_velocity_covariance) 
    {
        imu_data->add_angular_velocity_covariance(val);
    }
    imu_data->set_linear_acceleration_x(msg->linear_acceleration.x);
    imu_data->set_linear_acceleration_y(msg->linear_acceleration.y);
    imu_data->set_linear_acceleration_z(msg->linear_acceleration.z);
    for(double val : msg->linear_acceleration_covariance) 
    {
        imu_data->add_linear_acceleration_covariance(val);
    }

    grpc_client_->SendSensorData(request);
}

void SensorSubscriberNode::velodyne_callback(const sensor_msgs::msg::PointCloud2::SharedPtr msg)
{
    RCLCPP_DEBUG(this->get_logger(), "Received Velodyne data, preparing to stream.");

    ros_stream::SensorDataRequest request;
    request.set_sensor_id("velodyne_points_0");
    request.set_timestamp_sec(msg->header.stamp.sec);
    request.set_timestamp_nanosec(msg->header.stamp.nanosec);

    auto * pc_data = request.mutable_pointcloud_data();
    pc_data->set_height(msg->height);
    pc_data->set_width(msg->width);
    pc_data->set_is_dense(msg->is_dense);
    pc_data->set_data(msg->data.data(), msg->data.size());
    pc_data->set_is_bigendian(msg->is_bigendian);
    pc_data->set_point_step(msg->point_step);
    pc_data->set_row_step(msg->row_step);

    for(const auto& field : msg->fields) 
    {
        auto * pf = pc_data->add_fields();
        pf->set_name(field.name);
        pf->set_offset(field.offset);
        pf->set_datatype(field.datatype);
        pf->set_count(field.count);
    }

    grpc_client_->SendSensorData(request);
}

void SensorSubscriberNode::navsat_fix_callback(const sensor_msgs::msg::NavSatFix::SharedPtr msg, const std::string& sensor_id)
{
    RCLCPP_DEBUG(this->get_logger(), "Received NavSatFix data from %s, preparing to stream.", sensor_id.c_str());

    ros_stream::SensorDataRequest request;
    request.set_sensor_id(sensor_id);
    request.set_timestamp_sec(msg->header.stamp.sec);
    request.set_timestamp_nanosec(msg->header.stamp.nanosec);

    auto * data = request.mutable_navsat_fix_data();
    data->set_latitude(msg->latitude);
    data->set_longitude(msg->longitude);
    data->set_altitude(msg->altitude);
    for(double val : msg->position_covariance) 
    {
        data->add_position_covariance(val);
    }

    grpc_client_->SendSensorData(request);
}

void SensorSubscriberNode::odometry_callback(const nav_msgs::msg::Odometry::SharedPtr msg)
{
    RCLCPP_DEBUG(this->get_logger(), "Received Odometry data, preparing to stream.");

    ros_stream::SensorDataRequest request;
    request.set_sensor_id("navsat_odom");
    request.set_timestamp_sec(msg->header.stamp.sec);
    request.set_timestamp_nanosec(msg->header.stamp.nanosec);

    auto * data = request.mutable_odometry_data();
    data->set_pos_x(msg->pose.pose.position.x);
    data->set_pos_y(msg->pose.pose.position.y);
    data->set_pos_z(msg->pose.pose.position.z);
    data->set_orient_x(msg->pose.pose.orientation.x);
    data->set_orient_y(msg->pose.pose.orientation.y);
    data->set_orient_z(msg->pose.pose.orientation.z);
    data->set_orient_w(msg->pose.pose.orientation.w);
    for(double val : msg->pose.covariance) 
    {
        data->add_pose_covariance(val);
    }

    data->set_linear_x(msg->twist.twist.linear.x);
    data->set_linear_y(msg->twist.twist.linear.y);
    data->set_linear_z(msg->twist.twist.linear.z);
    data->set_angular_x(msg->twist.twist.angular.x);
    data->set_angular_y(msg->twist.twist.angular.y);
    data->set_angular_z(msg->twist.twist.angular.z);
    for(double val : msg->twist.covariance) 
    {
        data->add_twist_covariance(val);
    }

    grpc_client_->SendSensorData(request);
}

void SensorSubscriberNode::twist_callback(const geometry_msgs::msg::TwistWithCovarianceStamped::SharedPtr msg)
{
    RCLCPP_DEBUG(this->get_logger(), "Received Twist data, preparing to stream.");

    ros_stream::SensorDataRequest request;
    request.set_sensor_id("ublox_twist");
    request.set_timestamp_sec(msg->header.stamp.sec);
    request.set_timestamp_nanosec(msg->header.stamp.nanosec);

    auto * data = request.mutable_twist_data();
    data->set_linear_x(msg->twist.twist.linear.x);
    data->set_linear_y(msg->twist.twist.linear.y);
    data->set_linear_z(msg->twist.twist.linear.z);
    data->set_angular_x(msg->twist.twist.angular.x);
    data->set_angular_y(msg->twist.twist.angular.y);
    data->set_angular_z(msg->twist.twist.angular.z);
    for(double val : msg->twist.covariance) 
    {
        data->add_covariance(val);
    }

    grpc_client_->SendSensorData(request);
}