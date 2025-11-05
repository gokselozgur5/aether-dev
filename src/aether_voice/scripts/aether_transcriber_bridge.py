#!/usr/bin/env python3
"""
Aether Whisper Transcriber Bridge
Subprocess that handles Whisper transcription via stdin/stdout pipes
"""

import sys
import whisper
import numpy as np
import time

def main():
    # Get parameters from command line
    model_name = sys.argv[1] if len(sys.argv) > 1 else "base"
    sample_rate = int(sys.argv[2]) if len(sys.argv) > 2 else 16000
    chunk_duration = float(sys.argv[3]) if len(sys.argv) > 3 else 3.0
    
    # Calculate chunk size in samples
    chunk_size = int(sample_rate * chunk_duration)
    
    # Load Whisper model
    sys.stderr.write(f"Loading Whisper model: {model_name}...\n")
    sys.stderr.flush()
    model = whisper.load_model(model_name)
    sys.stderr.write(f"Model loaded successfully (sample_rate={sample_rate}, chunk_duration={chunk_duration}s)\n")
    sys.stderr.flush()
    
    # Signal ready
    print("READY", flush=True)
    
    # Audio buffer for accumulating samples
    audio_buffer = np.array([], dtype=np.int16)
    
    # Process audio stream
    while True:
        try:
            # Read raw int16 PCM data from stdin (non-blocking chunks)
            chunk_bytes = sys.stdin.buffer.read(8192)  # Read up to 8KB at a time
            
            if not chunk_bytes:
                # EOF - no more data
                break
            
            # Convert bytes to int16 numpy array
            chunk_samples = np.frombuffer(chunk_bytes, dtype=np.int16)
            
            # Append to buffer
            audio_buffer = np.concatenate([audio_buffer, chunk_samples])
            
            # Process when we have enough samples
            if len(audio_buffer) >= chunk_size:
                # Extract chunk
                audio_chunk = audio_buffer[:chunk_size]
                audio_buffer = audio_buffer[chunk_size:]
                
                # Convert int16 [-32768, 32767] to float32 [-1.0, 1.0]
                audio_float = audio_chunk.astype(np.float32) / 32768.0
                
                # Transcribe
                result = model.transcribe(audio_float, language="en", fp16=False)
                text = result["text"].strip()
                
                # Send result (only if non-empty)
                if text:
                    print(text, flush=True)
                    sys.stderr.write(f"Transcribed: {text}\n")
                    sys.stderr.flush()
            
        except KeyboardInterrupt:
            break
        except Exception as e:
            sys.stderr.write(f"Error: {str(e)}\n")
            sys.stderr.flush()
            # Continue processing on error
    
    sys.stderr.write("Transcriber bridge exiting\n")
    sys.stderr.flush()

if __name__ == "__main__":
    main()
