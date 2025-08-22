#!/bin/bash

# Test script for llama-cli with ET-SoC backend
# Usage: ./scripts/test-llama.sh [model_path]

MODEL=${1:-"/models/Llama-3.2-3B-Instruct-Q8_0.gguf"}
TIMESTAMP="$(date +%Y%m%d-%H%M%S)"
LOGFILE="/logs/test-${TIMESTAMP}.log"
OUTPUTFILE="/logs/output-${TIMESTAMP}.txt"

llama-cli \
  --model "$MODEL" \
  --log-file "$LOGFILE" \
  -no-cnv \
  -p "2+2=" \
  -n 2 \
  -v \
  > "$OUTPUTFILE"

echo "=== LOG FILE ==="
cat "$LOGFILE"
echo
echo "=== OUTPUT FILE ==="
cat "$OUTPUTFILE"
