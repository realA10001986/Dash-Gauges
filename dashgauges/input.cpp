/*
 * -------------------------------------------------------------------
 * Dash Gauges Panel
 * (C) 2023-2027 Thomas Winischhofer (A10001986)
 * https://github.com/realA10001986/Dash-Gauges
 * https://dg.out-a-ti.me
 * This code was written without the use of artificial intelligence.
 *
 * Input
 *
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

#include <Arduino.h>

#include "input.h"


/*
 * DGButton class
 * 
 * If a Long-Press-function is registered, a "press" is only reported only after
 * the button is released. If no such function is registered, a press is
 * reported immediately (after PressTicks have elapsed), regardless of a button
 * release. The latter mode is used for when the TCD is connected to trigger
 * time travels.
 */

/* pin: The pin to be used
 * activeLow: Set to true when the input level is LOW when the button is pressed, Default is true.
 * pullupActive: Activate the internal pullup when available. Default is true.
 */
DGButton::DGButton(const int pin, const bool activeLow, const bool pullupActive)
{
    _pin = pin;

    _buttonPressed = activeLow ? LOW : HIGH;
  
    _pullupActive = pullupActive;
}

void DGButton::begin()
{
    pinMode(_pin, _pullupActive ? INPUT_PULLUP : INPUT);
}

// Setup buttom timin:
// debounceDur: Number of millisec for a stable click to be assumed
// pressDur: Number of millisec to pass for a short press 
// lPressDur: Number of millisec to pass for a long press
// elPressDur: Number of millisec to pass for an extra long press
void DGButton::setTiming(const int debounceDur, const int pressDur, const int lPressDur, const int elPressDur)
{
    _debounceDur = debounceDur;
    _pressDur = pressDur;
    _longPressDur = lPressDur;
    _elongPressDur = elPressDur;
}

// Register function for short press event
void DGButton::attachPress(void (*newFunction)(void))
{
    _pressFunc = newFunction;
}

// Register function for long press start event
void DGButton::attachLongPressStart(void (*newFunction)(void))
{
    _longPressStartFunc = newFunction;
}

// Register function for long press stop event
void DGButton::attachLongPressStop(void (*newFunction)(void))
{
    _longPressStopFunc = newFunction;
}

// Register function for extra long press start event
void DGButton::attachELongPressStart(void (*newFunction)(void))
{
    _elongPressStartFunc = newFunction;
}

// Register function for extra long press stop event
void DGButton::attachELongPressStop(void (*newFunction)(void))
{
    _elongPressStopFunc = newFunction;
}

// Check input of the pin and advance the state machine
void DGButton::scan(void)
{
    unsigned long now = millis();
    unsigned long waitTime = now - _startTime;
    bool active = (digitalRead(_pin) == _buttonPressed);
    
    switch(_state) {
    case TCBS_IDLE:
        if(active) {
            transitionTo(TCBS_PRESSED);
            _startTime = now;
        }
        break;

    case TCBS_PRESSED:
        if((!active) && (waitTime < _debounceDur)) {  // de-bounce
            transitionTo(_lastState);
        } else if(!active) {
            transitionTo(TCBS_RELEASED);
            _startTime = now;
        } else {
            if(!_longPressStartFunc) {
                if(waitTime > _pressDur) {
                    if(_pressFunc) _pressFunc();
                    _pressNotified = true;
                }      
            } else if(waitTime > _longPressDur) {
                if(_longPressStartFunc) _longPressStartFunc(); 
                transitionTo(TCBS_LONGPRESS);
            }
        }
        break;

    case TCBS_RELEASED:
        if((active) && (waitTime < _debounceDur)) {  // de-bounce
            transitionTo(_lastState);
        } else if((!active) && (waitTime > _pressDur)) {
            if(!_pressNotified && _pressFunc) _pressFunc();
            reset();
        }
        break;
  
    case TCBS_LONGPRESS:
        if(!active) {
            transitionTo(TCBS_LONGPRESSEND);
            _startTime = now;
        } else if(_elongPressDur && (waitTime > _elongPressDur)) {
            if(_elongPressStartFunc) _elongPressStartFunc(); 
            transitionTo(TCBS_ELONGPRESS);
        }
        break;

    case TCBS_LONGPRESSEND:
        if((active) && (waitTime < _debounceDur)) { // de-bounce
            transitionTo(_lastState);
        } else if(waitTime >= _debounceDur) {
            if(_longPressStopFunc) _longPressStopFunc();
            reset();
        }
        break;

    case TCBS_ELONGPRESS:
        if(!active) {
            transitionTo(TCBS_ELONGPRESSEND);
            _startTime = now;
        }
        break;

    case TCBS_ELONGPRESSEND:
        if((active) && (waitTime < _debounceDur)) { // de-bounce
            transitionTo(_lastState);
        } else if(waitTime >= _debounceDur) {
            if(_elongPressStopFunc) _elongPressStopFunc();
            reset();
        }
        break;
        
    default:
        transitionTo(TCBS_IDLE);
        break;
    }
}

void DGButton::reset(void)
{
    _state = TCBS_IDLE;
    _lastState = TCBS_IDLE;
    _startTime = 0;
    _pressNotified = false;
}

/*
 * Private
 */

// Advance to new state
void DGButton::transitionTo(ButtonState nextState)
{
    _lastState = _state;
    _state = nextState;
}
 
