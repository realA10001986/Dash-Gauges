/*
 * -------------------------------------------------------------------
 * Dash Gauges Panel
 * (C) 2023-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Dash-Gauges
 * https://dg.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * Audio lib extensions
 * 
 * Parts of this are based on code by Earle F. Philhower, III
 * -------------------------------------------------------------------
 * License: Modified MIT NON-AI
 * 
 * Permission is hereby granted, free of charge, to any person or entity
 * obtaining copy of this software and associated documentation files 
 * (the "Software"), to deal in the Software without restriction, including 
 * without limitation the rights to use, copy, modify, merge, publish, 
 * distribute, sublicense, and/or sell copies of the Software, and to 
 * permit persons to whom the Software is furnished to do so, subject to 
 * the following conditions:
 *
 * 1. The above copyright notice and this permission notice in its entirety 
 *    shall be included in all copies or substantial portions of the Software.
 *
 * 2. Links inside the Software pointing to the original source must not be
 *    changed or removed.
 *
 * 3. The Software and any modifications made to it may not be used for the
 *    purpose of training or improving machine learning algorithms, including
 *    but not limited to artificial intelligence, natural language processing, 
 *    or data mining. This condition applies to any derivatives, modifications, 
 *    or updates based on the Software code. Any usage of the Software in an 
 *    AI-training dataset is considered a breach of this License.
 *
 * 4. The Software may not be included in any dataset used for training or
 *    improving machine learning algorithms, including but not limited to 
 *    artificial intelligence, natural language processing, or data mining.
 *
 * 5. Any person or organization found to be in violation of these restrictions
 *    will be subject to legal action and may be held liable for any damages
 *    resulting from such use.
 * 
 * 6. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 *    OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF 
 *    MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. 
 *    IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY 
 *    CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, 
 *    TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE 
 *    SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#include "dg_global.h"
#include "dg_audio_lib.h"

/***************************************************************************
 *
 * Extensions for AudioFileSource
 *
 ***************************************************************************/

AudioFileSourceLoop::~AudioFileSourceLoop()
{
    if(f) f.close();
}

uint32_t AudioFileSourceLoop::read(void *data, uint32_t len)
{
    uint32_t glen = 0, rlen = len, g, p, l = 5;
    
    switch(ftype) {
    case 1:
        while(l--) {
            if(endPos) {
                if((p = f.position()) < endPos) {
                    g = f.read((uint8_t *)data, (p + len > endPos) ? endPos - p : len);
                } else g = 0;
            } else {
                g = f.read((uint8_t *)data, len);
            }
            glen += g;
            len  -= g;
            if(!doPlayLoop || !len) return glen;
            data = (void *)((uint8_t *)data + g);
            seek(startPos, SEEK_SET);
        }
        break;
    case 2:
        while(ftype && (len > glen)) {
            if(csegLen >= rlen) {
                csegLen -= rlen;
                g = c_read((uint8_t *)data, rlen);
            } else {
                g = c_read((uint8_t *)data, csegLen);
                seekNext();
            }
            data = (void *)((uint8_t *)data + g);
            glen += g;
            rlen -= g;
        }
    }

    return glen;
}

bool AudioFileSourceLoop::seek(int32_t pos, int dir)
{
    if(!f) return false;
    if(dir == SEEK_SET)      return f.seek(pos);
    else if(dir == SEEK_CUR) return f.seek(f.position() + pos);
    else if(dir == SEEK_END) return f.seek(f.size() + pos);
    return false;
}

bool AudioFileSourceLoop::open_c(const char *filename, const int16_t *segs)
{
    uint32_t temp[3];
    int32_t *ftoc;
    int gsi = *segs;
    int si = 0;

    if(toc) { free(toc); toc = NULL; }

    segIdx = segOIdx = *segs * 2;
    
    if((toc = (int32_t *)malloc(segIdx * 4))) {
        if(open(filename)) {
            if(read((uint8_t *)&temp[0], 12) == 12) {
                int16_t hsegi = (temp[2] >> 2) - 2;
                if((ftoc = (int32_t *)malloc(temp[2]))) {
                    if(read((uint8_t *)ftoc, temp[2]) == temp[2]) {
                        while(gsi) {
                            if(segs[gsi] > hsegi) break;
                            toc[si++] = ftoc[segs[gsi]] - ftoc[segs[gsi] + 1];
                            toc[si++] = ~ftoc[segs[gsi--]];
                        }
                        if(!gsi) {
                            free(ftoc);
                            ftype = 2;
                            if(seekNext()) return true;
                        }
                    }
                }
            }
            close();
        }
        if(toc) { free(toc); toc = NULL; }
    }
    return false;
}

bool AudioFileSourceLoop::seekNext()
{
    if(!segIdx || !toc) {
        if(!doPlayLoop || !toc) {
            csegLen = csegOLen = ftype = 0;
            return false;
        } else {
            segIdx = segOIdx;
        }
    }

    f.seek(toc[--segIdx]);
    
    csegOLen = csegLen = toc[--segIdx];

    return true;
}

uint32_t AudioFileSourceLoop::c_read(uint8_t *buf, uint32_t len)
{
    return (*c)(buf, f.read(buf, len), maxSegs);
}

// SD -----------------------------------------------

AudioFileSourceSDLoop::AudioFileSourceSDLoop()
{
}

/*
AudioFileSourceSDLoop::AudioFileSourceSDLoop(const char *filename)
{
    open(filename);
}
*/

bool AudioFileSourceSDLoop::open(const char *filename)
{
    f = SD.open(filename, FILE_READ);
    ftype = 1;
    startPos = endPos = 0;
    doPlayLoop = false;
    return f;
}

// FlashFS -------------------------------------------

AudioFileSourceFSLoop::AudioFileSourceFSLoop()
{
}

/*
AudioFileSourceFSLoop::AudioFileSourceFSLoop(const char *filename)
{
    open(filename);
}
*/

bool AudioFileSourceFSLoop::open(const char *filename)
{
    f = LittleFS.open(filename, FILE_READ);
    ftype = 1;
    startPos = endPos = 0;
    doPlayLoop = false;
    return f;
}

/***************************************************************************
 *
 * Extensions for AudioGenerator
 *
 ***************************************************************************/

//define DBG_OUT audioLogger->printf_P

AudioGeneratorWAVLoop::AudioGeneratorWAVLoop()
{
    running = false;
    file = NULL;
    output = NULL;
    buffSize = 128;
    buff = NULL;
    buffPtr = 0;
    buffLen = 0;
}

AudioGeneratorWAVLoop::~AudioGeneratorWAVLoop()
{
    freeBuf();
}

bool AudioGeneratorWAVLoop::stop()
{
    //if(!running) return true;   // Nope
    running = false;
    freeBuf();
    output->stop();
    return file->close();
}

bool AudioGeneratorWAVLoop::isRunning()
{
    return running;
}

bool AudioGeneratorWAVLoop::freeBuf()
{
    if(buff) free(buff);
    buff = NULL;
    return false;
}

// Handle buffered reading, reload each time we run out of data
bool AudioGeneratorWAVLoop::GetBufferedData16x2(int16_t& destL, int16_t& destR)
{
    if(buffPtr >= buffLen) {
        buffPtr = 0;
        //uint32_t toRead = availBytes > buffSize ? buffSize : availBytes;
        //buffLen = file->read( buff, toRead );
        //availBytes -= buffLen;
        buffLen = file->read( buff, buffSize );
        if(buffPtr >= buffLen)
            return false; // No data left!
    }
    destL = *(int16_t *)(buff+buffPtr);
    buffPtr += 2;
    destR = *(int16_t *)(buff+buffPtr);
    buffPtr += 2;
    return true;
}

bool AudioGeneratorWAVLoop::GetBufferedData16(int16_t& dest)
{
    if(buffPtr >= buffLen) {
        buffPtr = 0;
        //uint32_t toRead = availBytes > buffSize ? buffSize : availBytes;
        //buffLen = file->read( buff, toRead );
        //availBytes -= buffLen;
        buffLen = file->read( buff, buffSize );
        if(buffPtr >= buffLen)
            return false; // No data left!
    }
    dest = *(int16_t *)(buff+buffPtr);
    buffPtr += 2;
    return true;
}

bool AudioGeneratorWAVLoop::GetBufferedData8(uint8_t& dest)
{
    if(buffPtr >= buffLen) {
        buffPtr = 0;
        //uint32_t toRead = availBytes > buffSize ? buffSize : availBytes;
        //buffLen = file->read( buff, toRead );
        //availBytes -= buffLen;
        buffLen = file->read( buff, buffSize );
        if(buffPtr >= buffLen)
            return false; // No data left!
    }
    dest = (uint8_t)buff[buffPtr++];
    return true;
}

bool AudioGeneratorWAVLoop::loop()
{
    if(!running) goto done; // Nothing to do here!

    // First, try and push in the stored sample.  If we can't, then punt and try later
    if(!output->ConsumeSample(sL, sR)) goto done; // Can't send, but no error detected

    // Try and stuff the buffer one sample at a time
    // TW: Unroll this
    if(bitsPerSample == 16) {
        if(channels == 2) {
            do
            {
                if(!GetBufferedData16x2(sL, sR)) stop();
            } while (running && output->ConsumeSample(sL, sR));
        } else {
            sR = 0;
            do
            {
                if(!GetBufferedData16(sL)) stop();
            } while (running && output->ConsumeSample(sL, sR));
        }
    } else if(bitsPerSample == 8) {
        uint8_t l, r = 0;
        do
        {
            if(!GetBufferedData8(l)) stop();
            sL = ((int16_t)l - 128) << 8;
            if(channels == 2) {
                if(!GetBufferedData8(r)) stop();
                sR = ((int16_t)r - 128) << 8;
            }
        } while (running && output->ConsumeSample(sL, sR));
    }

done:
    file->loop();
    output->loop();

    return running;
}

bool AudioGeneratorWAVLoop::ReadWAVInfo()
{
    uint32_t u32;
    uint16_t u16;
    int toSkip;
  
    // WAV specification document:
    // https://www.aelius.com/njh/wavemetatools/doc/riffmci.pdf
  
    // Header == "RIFF"
    if(!ReadU32(&u32)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if(u32 != 0x46464952) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, invalid RIFF header, got: %08X \n"), (uint32_t) u32);
        return false;
    }
  
    // Skip ChunkSize
    if(!ReadU32(&u32)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
  
    // Format == "WAVE"
    if(!ReadU32(&u32)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if(u32 != 0x45564157) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, invalid WAVE header, got: %08X \n"), (uint32_t) u32);
        return false;
    }
  
    // there might be JUNK or PAD - ignore it by continuing reading until we get to "fmt "
    while (1) {
        if(!ReadU32(&u32)) {
            //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
            return false;
        };
        if(u32 == 0x20746d66) break; // 'fmt '
    };
  
    // subchunk size
    if(!ReadU32(&u32)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if(u32 == 16) { toSkip = 0; }
    else if(u32 == 18) { toSkip = 18 - 16; }
    else if(u32 == 40) { toSkip = 40 - 16; }
    else {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, appears not to be standard PCM \n"));
        return false;
    } // we only do standard PCM
  
    // AudioFormat
    if(!ReadU16(&u16)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if(u16 != 1) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, AudioFormat appears not to be standard PCM \n"));
        return false;
    } // we only do standard PCM
  
    // NumChannels
    if(!ReadU16(&channels)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if((channels<1) || (channels>2)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, only mono and stereo are supported \n"));
        return false;
    } // Mono or stereo support only
  
    // SampleRate
    if(!ReadU32(&sampleRate)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if(sampleRate < 1) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, unknown sample rate \n"));
        return false;
    }  // Weird rate, punt.  Will need to check w/DAC to see if supported
  
    // Ignore byterate and blockalign
    if(!ReadU32(&u32)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if(!ReadU16(&u16)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
  
    // Bits per sample
    if(!ReadU16(&bitsPerSample)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    if((bitsPerSample!=8) && (bitsPerSample != 16)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, only 8 or 16 bits is supported \n"));
        return false;
    }  // Only 8 or 16 bits
  
    // Skip any extra header
    while (toSkip) {
        uint8_t ign;
        if(!ReadU8(&ign)) {
            //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
            return false;
        };
        toSkip--;
    }
  
    // look for data subchunk
    do {
      // id == "data"
      if(!ReadU32(&u32)) {
          //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
          return false;
      };
      if(u32 == 0x61746164) break; // "data"
      // Skip size, read until end of chunk
      if(!ReadU32(&u32)) {
          //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
          return false;
      };
      if(!file->seek(u32, SEEK_CUR)) {
          //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data, seek failed\n"));
          return false;
      }
    } while (1);
    if(!file->isOpen()) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, file is not open\n"));
        return false;
    };
  
    // Skip size, read until end of file...
    if(!ReadU32(&u32)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: failed to read WAV data\n"));
        return false;
    };
    //availBytes = u32;
  
    // TW: Set current pos as loop start pos
    startPos = file->getPos();
  
    // Now set up the buffer or fail
    buff = reinterpret_cast<uint8_t *>(malloc(buffSize));
    if(!buff) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::ReadWAVInfo: cannot read WAV, failed to set up buffer \n"));
        return false;
    };
    buffPtr = 0;
    buffLen = 0;

    // loop starts by pushing out samples, clear them here
    sL = sR = 0;
  
    return true;
}

bool AudioGeneratorWAVLoop::begin(AudioFileSource *source, AudioOutput *output)
{
    if(!source) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: failed: invalid source\n"));
        return false;
    }
    file = source;
    if(!output) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: invalid output\n"));
        return false;
    }
    this->output = output;
    if(!file->isOpen()) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: file not open\n"));
        return false;
    } // Error
  
    if(!ReadWAVInfo()) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: failed during ReadWAVInfo\n"));
        return false;
    }
  
    if(!output->SetRate(sampleRate)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: failed to SetRate in output\n"));
        return freeBuf();
    }
    // Output is always 16bit
    if(!output->SetBitsPerSample(16)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: failed to SetBitsPerSample in output\n"));
        return freeBuf();
    }
    if(!output->SetChannels(channels)) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: failed to SetChannels in output\n"));
        return freeBuf();
    }
    if(!output->begin()) {
        //DBG_OUT(PSTR("AudioGeneratorWAVLoop::begin: output's begin did not return true\n"));
        return freeBuf();
    }
  
    running = true;
  
    return true;
}

bool AudioGeneratorWAVLoop::beginQuick(AudioFileSource *source, AudioOutput *output, int chnls, uint32_t stPos)
{
    file = source;
    this->output = output;
    
    bitsPerSample = 16;
    channels = chnls;
    sampleRate = 44100;
    if(startPos = stPos) file->seek(startPos, SEEK_SET);
  
    //availBytes = 999999;  // unused
  
    // Now set up the buffer or fail
    buff = reinterpret_cast<uint8_t *>(malloc(buffSize));
    if(buff) {
        buffPtr = 0;
        buffLen = 0;

        // loop starts by pushing out samples, clear them here
        sL = sR = 0;
      
        if(output->SetRate(sampleRate)) {
            if(output->SetBitsPerSample(bitsPerSample)) {
                if(output->SetChannels(channels)) {
                    if(output->begin()) {
                        running = true;
                        return true;
                    }
                }
            }
        }
    }
    stop(); // stops i2c, closes file
    return false;
}
