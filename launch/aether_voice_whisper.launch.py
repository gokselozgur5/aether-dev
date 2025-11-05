#!/usr/bin/env python3
# Copyright 2025 Goske
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""
Launch file for AetherVoiceInputNode with WhisperBridge.

This launch file starts the voice input node with configurable parameters
for audio capture and Whisper transcription.

Usage:
    ros2 launch aether_os aether_voice_whisper.launch.py
    ros2 launch aether_os aether_voice_whisper.launch.py whisper_model:=small
    ros2 launch aether_os aether_voice_whisper.launch.py enable_audio_capture:=false
"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
import os
from ament_index_python.packages import get_package_share_directory


def generate_launch_description():
    # Declare launch arguments
    whisper_model_arg = DeclareLaunchArgument(
        'whisper_model',
        default_value='base',
        description='Whisper model to use (tiny, base, small, medium, large)'
    )

    sample_rate_arg = DeclareLaunchArgument(
        'sample_rate',
        default_value='16000',
        description='Audio sample rate in Hz'
    )

    channels_arg = DeclareLaunchArgument(
        'channels',
        default_value='1',
        description='Number of audio channels (1=mono, 2=stereo)'
    )

    enable_audio_capture_arg = DeclareLaunchArgument(
        'enable_audio_capture',
        default_value='true',
        description='Enable audio capture from microphone (true/false)'
    )

    voice_topic_arg = DeclareLaunchArgument(
        'voice_topic',
        default_value='/voice_text',
        description='Topic to publish transcribed text'
    )

    auto_restart_arg = DeclareLaunchArgument(
        'auto_restart',
        default_value='true',
        description='Enable automatic subprocess restart on crash'
    )

    max_restart_attempts_arg = DeclareLaunchArgument(
        'max_restart_attempts',
        default_value='3',
        description='Maximum number of subprocess restart attempts'
    )

    # Try to find the script path in the install directory
    try:
        pkg_dir = get_package_share_directory('aether_voice')
        script_path = os.path.join(pkg_dir, '..', 'lib', 'aether_voice', 'aether_transcriber_bridge.py')
    except:
        # Fallback to relative path
        script_path = 'aether_transcriber_bridge.py'

    script_path_arg = DeclareLaunchArgument(
        'script_path',
        default_value=script_path,
        description='Path to aether_transcriber_bridge.py script'
    )

    # Voice input node with WhisperBridge
    voice_node = Node(
        package='aether_voice',
        executable='aether_voice_whisper_node',
        name='aether_voice_input',
        output='screen',
        parameters=[{
            'whisper_model': LaunchConfiguration('whisper_model'),
            'sample_rate': LaunchConfiguration('sample_rate'),
            'channels': LaunchConfiguration('channels'),
            'enable_audio_capture': LaunchConfiguration('enable_audio_capture'),
            'voice_topic': LaunchConfiguration('voice_topic'),
            'auto_restart': LaunchConfiguration('auto_restart'),
            'max_restart_attempts': LaunchConfiguration('max_restart_attempts'),
            'script_path': LaunchConfiguration('script_path'),
        }],
        remappings=[
            # Add any topic remappings here if needed
        ],
    )

    return LaunchDescription([
        # Declare all launch arguments
        whisper_model_arg,
        sample_rate_arg,
        channels_arg,
        enable_audio_capture_arg,
        voice_topic_arg,
        auto_restart_arg,
        max_restart_attempts_arg,
        script_path_arg,

        # Launch the node
        voice_node,
    ])
