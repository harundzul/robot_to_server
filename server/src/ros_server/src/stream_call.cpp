#include <ros_server/stream_call.hpp>

StreamCall::StreamCall(ros_stream::Stream::AsyncService* service, grpc::ServerCompletionQueue* cq, rclcpp::Logger logger) : service_(service), cq_(cq), logger_(logger), reader_(&ctx_), status_(CREATE) 
{
    Proceed();
}

void StreamCall::Proceed(bool ok) 
{
    if (status_ == CREATE) 
    {
        status_ = PROCESS;
        service_->RequestStreamSensorData(&ctx_, &reader_, cq_, cq_, this);
    } 
    
    else if (status_ == PROCESS) 
    {
        if (!ok) 
        {
            RCLCPP_WARN(logger_, "Stream broke on creation. Finishing.");
            status_ = FINISH;
            // The reader is not valid, so we can't call Finish on it.
            // Just delete this instance.
            delete this;
            return;
        }

        // A new stream has been created.
        // Spawn a new call to accept the next one.
        new StreamCall(service_, cq_, logger_);

        RCLCPP_INFO(logger_, "New client stream started.");
        status_ = READ;
        reader_.Read(&request_, this);
    } 
    
    else if (status_ == READ) 
    {
        if (ok) 
        {
            // A message was successfully read.
            PrintSensorData(request_);
            points_received_++;
            // Ask for the next message.
            reader_.Read(&request_, this);
        } 
        
        else 
        {
            // `ok` is false, meaning client has finished writing.
            RCLCPP_INFO(logger_, "Client finished streaming. Received %d points.", points_received_);
            status_ = FINISH;
            summary_.set_points_received(points_received_);
            summary_.set_summary_message("Stream finished successfully.");
            reader_.Finish(summary_, grpc::Status::OK, this);
        }
    } 
    
    else 
    { // FINISH
        RCLCPP_DEBUG(logger_, "Finished processing stream. Deleting call data.");
        // The `Finish` operation has completed.
        // We can now delete this `StreamCall` instance.
        delete this;
    }
}

void StreamCall::PrintSensorData(const ros_stream::SensorDataRequest& request) 
{
    RCLCPP_INFO(logger_, "Received data for sensor_id: %s at timestamp %ld.%u", request.sensor_id().c_str(), request.timestamp_sec(), request.timestamp_nanosec());

    switch (request.data_payload_case()) 
    {
        case ros_stream::SensorDataRequest::kImuData:
            RCLCPP_INFO(logger_, "  Payload: ImuData (orient_x: %f)", request.imu_data().orientation_x());
            break;
        case ros_stream::SensorDataRequest::kPointcloudData:
            RCLCPP_INFO(logger_, "  Payload: PointCloud2Data (height: %u, width: %u)", request.pointcloud_data().height(), request.pointcloud_data().width());
            break;
        case ros_stream::SensorDataRequest::kNavsatFixData: 
        {
            const auto& nav = request.navsat_fix_data();
            const auto& cov = nav.position_covariance();

            std::ostringstream cov_str;
            for (int i = 0; i < cov.size(); ++i) 
            {
                cov_str << cov.Get(i);
                if (i + 1 < cov.size()) cov_str << ", ";
            }

            RCLCPP_INFO(
                logger_,
                "  Payload: NavSatFixData (lat: %f, lon: %f, alt: %f, position_covariance: [%s])",
                nav.latitude(),
                nav.longitude(),
                nav.altitude(),
                cov_str.str().c_str());
            break;
        }
        case ros_stream::SensorDataRequest::kOdometryData:
            RCLCPP_INFO(logger_, "  Payload: OdometryData (pos_x: %f, pos_y: %f)", request.odometry_data().pos_x(), request.odometry_data().pos_y());
            break;
        case ros_stream::SensorDataRequest::kTwistData:
            RCLCPP_INFO(logger_, "  Payload: TwistStampedData (linear_x: %f)", request.twist_data().linear_x());
            break;
        case ros_stream::SensorDataRequest::DATA_PAYLOAD_NOT_SET:
            RCLCPP_INFO(logger_, "  Payload: Not set.");
            break;
        default:
            RCLCPP_WARN(logger_, "  Payload: Unknown type.");
            break;
    }
}