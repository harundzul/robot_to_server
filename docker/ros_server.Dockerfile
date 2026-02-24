FROM osrf/ros:jazzy-desktop
ARG USERNAME=harun
ARG USER_UID=1000
ARG USER_GID=$USER_UID

# Delete user if it exists in container (e.g Ubuntu Noble: ubuntu)
RUN if id -u $USER_UID ; then userdel `id -un $USER_UID` ; fi

# Create the user
RUN groupadd --gid $USER_GID $USERNAME \
    && useradd --uid $USER_UID --gid $USER_GID -m $USERNAME \
    #
    # Update package lists, install all dependencies, grant sudo, upgrade, and clean up in a single layer.
    && apt-get update \
    && apt-get install -y \
        sudo \
        python3-pip \
        protobuf-compiler-grpc \
        libgrpc++-dev \
        nano \
        iproute2 \
        iputils-ping \
    # --- Add other system libraries here --- \
    && echo $USERNAME ALL=\(root\) NOPASSWD:ALL > /etc/sudoers.d/$USERNAME \
    && chmod 0440 /etc/sudoers.d/$USERNAME \
    && apt-get upgrade -y \
    # Clean up apt-cache to reduce image size
    && rm -rf /var/lib/apt/lists/*

ENV SHELL /bin/bash
ENV PROJECT_ROOT=/home/$USERNAME/robot_to_server
ENV ROS_WS=$PROJECT_ROOT/server

# ********************************************************
# * Anything else you want to do like clean up goes here *
# ********************************************************

# [Optional] Set the default user. Omit if you want to keep the default as root.
USER $USERNAME

# Source ROS and workspace setup scripts in .bashrc for interactive shells
RUN echo "source /opt/ros/jazzy/setup.bash" >> /home/$USERNAME/.bashrc && \
    echo "source /usr/share/colcon_cd/function/colcon_cd.sh" >> /home/$USERNAME/.bashrc && \
    echo "export _colcon_cd_root=/opt/ros/jazzy/" >> /home/$USERNAME/.bashrc && \
    echo "source /usr/share/colcon_argcomplete/hook/colcon-argcomplete.bash" >> /home/$USERNAME/.bashrc && \
    echo "if [ -f $ROS_WS/install/setup.bash ]; then source $ROS_WS/install/setup.bash; fi" >> /home/$USERNAME/.bashrc
RUN mkdir -p $ROS_WS/src
WORKDIR $ROS_WS
CMD ["/bin/bash"]
