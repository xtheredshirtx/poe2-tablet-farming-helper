#!/bin/bash
# Speaks script.txt with Kokoro (Apache 2.0) through sherpa-onnx, one WAV a line.
#   voice.sh <sherpa-onnx-offline-tts.exe> <kokoro model folder> <out folder> [speaker, 3 = Heart] [length, 1.06 = a little slower]
# Kokoro skips words it does not know: they go in say.txt, and this fails when one is missing.
set -euo pipefail
here=$(dirname "$0"); exe=$1; m=$2; out=$3; who=${4:-3}; slow=${5:-1.06}
mkdir -p "$out"; log="$out/log.txt"; : > "$log"
awk 'NR==FNR{mine[$1]=1;print;next} !($1 in mine)' "$here/say.txt" "$m/lexicon-us-en.txt" > "$out/lexicon.txt"
while IFS='|' read -r id text; do
  # [shown|spoken], then "the" and "to" as they sound before a vowel
  text=$(sed -E 's/\r$//; s/\[[^]|]*\|([^]]*)\]/\1/g; s/Exile 2/Exile two/g; s/\b([Tt])he ([aeioAEIO])/\1heev \2/g; s/\b([Tt])heev (one)/\1he \2/g; s/\bto ([aeioAEIO])/tuv \1/g' <<<"$text")
  # A sentence at a time, so the captions know when each one ends
  : > "$out/list"; : > "$out/$id.txt"; n=0; at=0
  while read -r sentence; do
    n=$((n+1))
    nice -n 19 "$exe" --kokoro-model="$m/model.onnx" --kokoro-voices="$m/voices.bin" --kokoro-tokens="$m/tokens.txt" --kokoro-lexicon="$out/lexicon.txt" \
      --kokoro-length-scale="$slow" --tts-silence-scale=0.7 --num-threads=4 --sid="$who" --output-filename="$out/raw.wav" "$sentence" </dev/null >>"$log" 2>&1
    # Quiet ends off, then a pause of 0.45 seconds
    ffmpeg -hide_banner -loglevel error -y -i "$out/raw.wav" -af "silenceremove=start_periods=1:start_threshold=-50dB:start_silence=0.03,areverse,silenceremove=start_periods=1:start_threshold=-50dB:start_silence=0.03,areverse,apad=pad_dur=0.45" -ac 1 -c:a pcm_s16le -bitexact "$out/raw$n.wav" </dev/null
    echo "file 'raw$n.wav'" >> "$out/list"
    at=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$out/raw$n.wav" | awk -v a="$at" "{print a+\$1}")
    awk -v a="$at" "BEGIN{print a-0.2}" >> "$out/$id.txt"
  done < <(sed -E "s/([.!?]) +/\1\n/g" <<<"$text")
  ffmpeg -hide_banner -loglevel error -y -f concat -i "$out/list" -c copy -bitexact "$out/$id.wav" </dev/null
done < "$here/script.txt"
rm "$out"/raw*.wav "$out/list"
if grep "OOV" "$log"; then echo "Add these words to say.txt"; exit 1; fi
