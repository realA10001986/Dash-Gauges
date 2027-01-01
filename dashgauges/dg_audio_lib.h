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

#ifndef _DG_AUDIO_LIB_H
#define _DG_AUDIO_LIB_H

#include "src/ESP8266Audio/AudioFileSource.h"
#include "src/SD/SD-new.h"
#include <LittleFS.h>

#include "src/ESP8266Audio/AudioGenerator.h"

/*
 * Extensions for AudioFileSource
 */

class AudioFileSourceLoop : public AudioFileSource
{
    public:
        AudioFileSourceLoop() { maxSegs = 5; };
        ~AudioFileSourceLoop();
        
        virtual bool open(const char *filename) = 0;
        bool open_c(const char *filename, const int16_t *segs);
        uint32_t read(void *data, uint32_t len) override;
        bool seek(int32_t pos, int dir) override;
        bool close() override                    { if(toc) { free(toc); toc = NULL; } f.close(); return true; }
        bool isOpen() override                   { return f ? true : false; }
        uint32_t getSize() override              { return f ? f.size() : 0; }
        uint32_t getPos() override               { return f ? ((ftype == 2) ? (csegOLen - csegLen) : f.position()) : 0; }
        void setStartPos(int32_t newStartPos)    { startPos = newStartPos; }
        void setPlayLoop(bool playLoop)          { doPlayLoop = playLoop; }
        void setEndPos(int32_t newEndPos)        { endPos = newEndPos; }
        uint32_t (*c)(uint8_t *, uint32_t, uint32_t) = NULL;

    protected:
        File    f;
        int32_t startPos = 0, endPos = 0;
        bool    doPlayLoop = false;
        int     ftype = 0;
    
    private:
        bool     seekNext();
        uint32_t c_read(uint8_t *buf, uint32_t len);
    
        int32_t  *toc = NULL;
        int      segIdx = 0, segOIdx = 0;
        uint32_t csegLen = 0, csegOLen = 0;
        uint32_t maxSegs = 0;
};

class AudioFileSourceSDLoop : public AudioFileSourceLoop
{
    public:
        AudioFileSourceSDLoop();
        //AudioFileSourceSDLoop(const char *filename);
    
        bool open(const char *filename) override;
};

class AudioFileSourceFSLoop : public AudioFileSourceLoop
{
    public:
        AudioFileSourceFSLoop();
        //AudioFileSourceFSLoop(const char *filename);
        
        bool open(const char *filename) override;
};

/*
 * Extensions for AudioGenerator
 */

class AudioGeneratorWAVLoop : public AudioGenerator
{
    public:
        AudioGeneratorWAVLoop();
        virtual ~AudioGeneratorWAVLoop() override;
        virtual bool begin(AudioFileSource *source, AudioOutput *output) override;
        bool beginQuick(AudioFileSource *source, AudioOutput *output, int chnls, uint32_t stPos);
        virtual bool loop() override;
        virtual bool stop() override;
        virtual bool isRunning() override;
        void SetBufferSize(int sz) { buffSize = sz; }
    
        uint32_t startPos = 0;

    private:
        bool freeBuf();
        bool ReadU32(uint32_t *dest) { return file->read(reinterpret_cast<uint8_t*>(dest), 4); }
        bool ReadU16(uint16_t *dest) { return file->read(reinterpret_cast<uint8_t*>(dest), 2); }
        bool ReadU8(uint8_t *dest) { return file->read(reinterpret_cast<uint8_t*>(dest), 1); }
        bool GetBufferedData16x2(int16_t& destL, int16_t& destR);
        bool GetBufferedData16(int16_t& dest);
        bool GetBufferedData8(uint8_t& dest);
        bool ReadWAVInfo();

    protected:

        // WAV info
        uint16_t channels;
        uint32_t sampleRate;
        uint16_t bitsPerSample;
        
        //uint32_t availBytes;
    
        // We need to buffer some data in-RAM to avoid doing 1000s of small reads
        uint32_t buffSize;
        uint8_t *buff;
        uint16_t buffPtr;
        uint16_t buffLen;
};

#endif
