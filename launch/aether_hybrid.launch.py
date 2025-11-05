from launch import LaunchDescription
from launch.actions import ExecuteProcess
from launch_ros.actions import Node

def generate_launch_description():
    return LaunchDescription([
        # C++ Voice Listener Node
        Node(
            package='aether_voice',
            executable='voice_listener_node',
            name='voice_listener',
            output='screen'
        ),

        # C++ Action Dispatcher Node
        Node(
            package='aether_actions',
            executable='action_dispatcher_node',
            name='action_dispatcher',
            output='screen'
        ),

        # Rust GPT-4 Core Node (via ExecuteProcess)
        ExecuteProcess(
            cmd=['cargo', 'run', '--manifest-path',
                 'src/aether_core/Cargo.toml'],
            output='screen',
            cwd='.'
        ),
    ])
