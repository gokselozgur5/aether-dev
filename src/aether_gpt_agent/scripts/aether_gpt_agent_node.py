#!/usr/bin/env python3
"""
Aether GPT Agent Node
Intelligent voice assistant powered by Ollama (Local LLM)
"""

import os
import json
import requests
import rclpy
from rclpy.node import Node
from std_msgs.msg import String

class AetherGPTAgent(Node):
    def __init__(self):
        super().__init__('aether_gpt_agent')
        
        # Ollama configuration
        self.ollama_url = os.getenv('OLLAMA_URL', 'http://host.docker.internal:11434')
        self.model = os.getenv('OLLAMA_MODEL', 'llama3.1:8b')
        
        # System prompt for Aether
        self.system_prompt = """You are Aether, a calm and helpful AI voice assistant.

Your personality:
- Calm, friendly, and professional
- Concise but warm responses (1-3 sentences)
- Helpful and proactive
- Natural conversational style

Keep responses brief unless asked for details."""
        
        # Conversation history
        self.conversation_history = []
        
        # Speech accumulation for handling partial transcriptions
        self.speech_buffer = ""
        self.last_speech_time = None
        self.silence_threshold = 2.0  # seconds of silence before processing
        self.is_processing = False
        self.is_speaking = False  # Track when TTS is speaking to prevent echo
        
        # ROS2 setup
        self.voice_sub = self.create_subscription(
            String,
            '/voice_text',
            self.voice_callback,
            10
        )
        
        # Subscribe to speaking status to prevent echo
        self.speaking_sub = self.create_subscription(
            String,
            '/aether_speaking',
            self.speaking_callback,
            10
        )
        
        self.response_pub = self.create_publisher(
            String,
            '/aether_response',
            10
        )
        
        # Publisher to signal when TTS is speaking (to mute mic)
        self.speaking_pub = self.create_publisher(
            String,
            '/aether_speaking',
            10
        )
        
        # Statistics
        self.total_requests = 0
        
        # Timer to check for silence and process accumulated speech
        self.silence_timer = self.create_timer(0.5, self.check_silence)
        
        # Test Ollama connection
        try:
            response = requests.get(f'{self.ollama_url}/api/tags', timeout=5)
            if response.status_code == 200:
                self.get_logger().info(f'✅ Connected to Ollama at {self.ollama_url}')
                self.get_logger().info(f'Using model: {self.model}')
            else:
                self.get_logger().warn(f'Ollama connection issue: {response.status_code}')
        except Exception as e:
            self.get_logger().error(f'Cannot connect to Ollama: {str(e)}')
            self.get_logger().error('Make sure Ollama is running: ollama serve')
        
        self.get_logger().info('Aether GPT Agent started (Ollama)')
        self.get_logger().info('Listening on /voice_text')
        self.get_logger().info('Publishing to /aether_response')
    
    def voice_callback(self, msg):
        """Handle incoming voice transcriptions - accumulate until silence"""
        import time
        
        user_text = msg.data.strip()
        
        if not user_text or user_text == "...":
            return
        
        # Ignore if we're currently speaking (prevents echo/feedback)
        if self.is_speaking:
            self.get_logger().debug(f'Ignoring echo while speaking: {user_text}')
            return
        
        # Don't accumulate if already processing
        if self.is_processing:
            self.get_logger().debug(f'Ignoring input while processing: {user_text}')
            return
        
        # Accumulate speech
        if self.speech_buffer:
            self.speech_buffer += " " + user_text
        else:
            self.speech_buffer = user_text
        
        # Update last speech time
        self.last_speech_time = time.time()
        
        self.get_logger().debug(f'Accumulated: {self.speech_buffer}')
    
    def speaking_callback(self, msg):
        """Track when TTS is speaking to prevent echo"""
        if msg.data == "start":
            self.is_speaking = True
            self.get_logger().debug('TTS started speaking - muting input')
        elif msg.data == "stop":
            self.is_speaking = False
            self.get_logger().debug('TTS stopped speaking - unmuting input')
    
    def check_silence(self):
        """Check if enough silence has passed to process accumulated speech"""
        import time
        
        if not self.speech_buffer or self.is_processing or self.is_speaking:
            return
        
        if self.last_speech_time is None:
            return
        
        # Check if silence threshold exceeded
        silence_duration = time.time() - self.last_speech_time
        
        if silence_duration >= self.silence_threshold:
            # Process the accumulated speech
            self.process_speech(self.speech_buffer)
            self.speech_buffer = ""
            self.last_speech_time = None
    
    def process_speech(self, user_text):
        """Process complete user speech with Ollama"""
        self.is_processing = True
        self.get_logger().info(f'User: {user_text}')
        
        try:
            # Build conversation context
            messages = [{"role": "system", "content": self.system_prompt}]
            
            # Add conversation history
            for exchange in self.conversation_history:
                messages.append(exchange)
            
            # Add current user message
            messages.append({"role": "user", "content": user_text})
            
            # Call Ollama API
            payload = {
                "model": self.model,
                "messages": messages,
                "stream": False,
                "options": {
                    "temperature": 0.7,
                    "num_predict": 150
                }
            }
            
            response = requests.post(
                f'{self.ollama_url}/api/chat',
                json=payload,
                timeout=30
            )
            
            if response.status_code != 200:
                raise Exception(f"HTTP {response.status_code}: {response.text}")
            
            # Extract response
            result = response.json()
            assistant_message = result['message']['content'].strip()
            
            # Update conversation history
            self.conversation_history.append({"role": "user", "content": user_text})
            self.conversation_history.append({"role": "assistant", "content": assistant_message})
            
            # Keep history manageable (last 10 exchanges)
            if len(self.conversation_history) > 20:
                self.conversation_history = self.conversation_history[-20:]
            
            # Update statistics
            self.total_requests += 1
            
            # Signal that we're about to speak (so voice input can ignore)
            speaking_msg = String()
            speaking_msg.data = "start"
            self.speaking_pub.publish(speaking_msg)
            
            # Publish response
            response_msg = String()
            response_msg.data = assistant_message
            self.response_pub.publish(response_msg)
            
            self.get_logger().info(f'Aether: {assistant_message}')
            self.get_logger().info(f'Stats: {self.total_requests} requests')
            
            # Wait for TTS to finish (estimate: ~150 words/min = 2.5 words/sec)
            import time
            word_count = len(assistant_message.split())
            estimated_duration = word_count / 2.5
            time.sleep(estimated_duration + 1)  # Add 1 sec buffer
            
            # Signal speaking is done
            speaking_msg.data = "stop"
            self.speaking_pub.publish(speaking_msg)
            
        except Exception as e:
            self.get_logger().error(f'Ollama error: {str(e)}')
            
            # Publish error response
            error_msg = String()
            error_msg.data = "I'm having trouble processing that right now."
            self.response_pub.publish(error_msg)
        
        finally:
            self.is_processing = False

def main(args=None):
    rclpy.init(args=args)
    node = AetherGPTAgent()
    
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()
