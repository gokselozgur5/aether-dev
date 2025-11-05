#!/usr/bin/env python3
"""
Aether TTS Node
Text-to-Speech output using Coqui TTS (free, local, female voice)
"""

import os
import tempfile
import subprocess
import rclpy
from rclpy.node import Node
from std_msgs.msg import String

class AetherTTS(Node):
    def __init__(self):
        super().__init__('aether_tts')
        
        # Check if TTS is available
        self.tts_available = self.check_tts()
        
        if not self.tts_available:
            self.get_logger().warn('TTS not installed - will only log responses')
            self.get_logger().info('To install: pip install TTS')
        
        # ROS2 setup
        self.response_sub = self.create_subscription(
            String,
            '/aether_response',
            self.response_callback,
            10
        )
        
        # Statistics
        self.total_responses = 0
        
        self.get_logger().info('Aether TTS started')
        self.get_logger().info('Listening on /aether_response')
        if self.tts_available:
            self.get_logger().info('Voice: Female, natural (Google TTS)')
    
    def check_tts(self):
        """Check if TTS is installed"""
        try:
            import gtts
            return True
        except ImportError:
            return False
    
    def response_callback(self, msg):
        """Handle incoming text responses and convert to speech"""
        text = msg.data.strip()
        
        if not text:
            return
        
        self.get_logger().info(f'🔊 Aether: {text}')
        self.total_responses += 1
        
        if self.tts_available:
            try:
                self.speak(text)
            except Exception as e:
                self.get_logger().error(f'TTS error: {str(e)}')
        
        if self.total_responses % 10 == 0:
            self.get_logger().info(f'Stats: {self.total_responses} responses spoken')
    
    def speak(self, text):
        """Convert text to speech and play"""
        try:
            from gtts import gTTS
            
            # Generate speech to temp file
            with tempfile.NamedTemporaryFile(suffix='.mp3', delete=False) as f:
                output_file = f.name
            
            # Use gTTS with female voice (slow=False for natural speed)
            tts = gTTS(text=text, lang='en', slow=False, tld='com')
            tts.save(output_file)
            
            # Play audio using system player
            self.play_audio(output_file)
            
            # Cleanup
            os.unlink(output_file)
            
        except Exception as e:
            self.get_logger().error(f'Speech generation failed: {str(e)}')
    
    def play_audio(self, audio_file):
        """Play audio file using system audio player"""
        try:
            # macOS
            if os.path.exists('/usr/bin/afplay'):
                subprocess.run(['afplay', audio_file], check=True)
            # Linux with paplay (PulseAudio)
            elif os.path.exists('/usr/bin/paplay'):
                subprocess.run(['paplay', audio_file], check=True)
            # Linux with aplay (ALSA)
            elif os.path.exists('/usr/bin/aplay'):
                subprocess.run(['aplay', audio_file], check=True)
            else:
                self.get_logger().warn('No audio player found')
        except Exception as e:
            self.get_logger().error(f'Audio playback failed: {str(e)}')

def main(args=None):
    rclpy.init(args=args)
    node = AetherTTS()
    
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()
