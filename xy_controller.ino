// TODO FOR NEXT TIME: don't let it send a negative midi value, fix the nesting of the midi transmits

#include <Trill.h>

Trill trillSensor;
boolean touchActive = false;

// initialize xyz values (units of midi)
int x_val = 0;
int y_val = 0;
int z_val = 0; 
// TODO: IMPLEMENT DEPTH!!!

// max finger depth (based on my right index finger)
int max_finger_depth = 3566;

bool threeFingerRelease;  
float resetMsecsElapsed, resetSecsElapsed;
float resetDistTraveled;
float maxXYDist = 0;  // units of midi
float resetXval, resetYval, resetZval;
float remainingXYDist = 0;  // units of midi
float resetAccel;  // range from min of 100 to max of 100000
// TODO: finger depth corresponds to log scale from 100 to 100000

// computes diagonal position from x y in the moment that 3 finger touch is triggered
float diagPosition(int x_pos, int y_pos, int z_pos) {
  float position = sqrt(pow(x_pos, 2) + pow(y_pos, 2) + pow(z_pos, 2));
  return position;
}

// converts acceleration to distance traveled over a defined time
float distTraveled(float accel, float elapsedSecs) {
  float distance = (accel * pow(elapsedSecs, 2))/2;
  return distance;
} 

void setup() {
  // Initialise serial and touch sensor
  Serial.begin(115200);
  int ret = trillSensor.setup(Trill::TRILL_SQUARE);
  if(ret != 0) {
    Serial.println("failed to initialise trillSensor");
    Serial.print("Error code: ");
    Serial.println(ret);
  } 
  else {
    Serial.println("Success initialising trillSensor");
  }
}

void loop() {
  const int midi_chan = 1;  // midi channel

  int refreshFreq = 50;  // Read 1000/refreshFreq = 20 times per second. 
  // float resetAccel = 20;  // in midi values per sec^2, traveling on the diagonal

  // set xyz controller numbers - need to change to something that doesn't conflict with keyboard
  int x_controller = 21;
  int y_controller = 22;
  int z_controller = 23;
  
  // initialize data we grab from trill
  int xPos, yPos, zPos, vTouches, hTouches, maxTouches;

  // if (threeFingerRelease){
  //   Serial.print("THREE FINGER RELEASE!");
  // }

  delay(refreshFreq); 
  // Serial.print("running \n");
  trillSensor.read();

  // basically when you rotate your fingers 90 degrees the axis flips, 
  // so need to capture horizontal and vertical touches
  vTouches = trillSensor.getNumTouches();  // vertical axis
  hTouches = trillSensor.getNumHorizontalTouches();  // horizontal axis
  maxTouches = max(hTouches, vTouches);

  // get location of first touch
  xPos = trillSensor.touchHorizontalLocation(0);
  yPos = trillSensor.touchLocation(0);
  zPos = trillSensor.touchSize(0);  // note that this is only grabbing the size of first finger to touch upon 3-finger tap

  // if no touches registered in the moment...
  if(maxTouches == 0) {
    // threeFingerRelease indicates that the 3-finger touch to reset to 0,0 is still being released
    // if threeFingerRelease is true and no touches registered, turn off threeFingerRelease
    if(threeFingerRelease) {
      threeFingerRelease = 0;
    }   

    // if gradual three finger reset is in progress, continue returning midi value to 0,0
    if(remainingXYDist > 0){
      resetMsecsElapsed = resetMsecsElapsed += refreshFreq;  // add refresh frequency (msecs) to elapsed time each loop
      resetSecsElapsed = resetMsecsElapsed/1000;  // convert to secs
      resetDistTraveled = distTraveled(resetAccel, resetSecsElapsed);  // distance traveled on diagonal in midi
      remainingXYDist = maxXYDist - resetDistTraveled;  // remaining distance to 0,0,0 on xyz axes --> can transmit as midi
      
      // now convert remaining distance on diagonal to x and y coordinates so it can be transmitted to midi
      x_val = fmax(0, (remainingXYDist/maxXYDist)*resetXval);
      y_val = fmax(0, (remainingXYDist/maxXYDist)*resetYval);
      z_val = fmax(0, (remainingXYDist/maxXYDist)*resetZval);

      // Serial.print("reset secs elapsed: ");
      // Serial.print(resetSecsElapsed);
      // Serial.print(") \n");

      Serial.print("remaining x y distance: ");
      Serial.print(x_val);
      Serial.print(" ");
      Serial.print(y_val);
      Serial.print(" ");
      Serial.print(z_val);
      Serial.print(") \n");
      
      usbMIDI.sendControlChange(x_controller, x_val, 1);
      usbMIDI.sendControlChange(y_controller, y_val, 1);
      usbMIDI.sendControlChange(z_controller, z_val, 1);

      Serial.print("midi coords: (");
      Serial.print(x_val);
      Serial.print(",");
      Serial.print(y_val);
      Serial.print(",");
      Serial.print(z_val);
      Serial.print(") \n");
      touchActive = true;
    }
    
  }
  

  // if threeFingerRelease is off and any touches sensed...
  else if(!threeFingerRelease & maxTouches > 0) {  
    Serial.print(hTouches);
    Serial.print(" h touches");
    Serial.print(" ");
    Serial.print(vTouches);
    Serial.print(" v touches");

    Serial.print(" //// ");
    
    bool threeOrMore = maxTouches >= 3;
 
    if(threeOrMore) {  // 3 finger tap
    
    // Once 3 finger touch is registered... 
    resetAccel = pow(10, 2 + 5*zPos/max_finger_depth);  // finger depth maps to exponential scale of accel from 10 to 100k
    threeFingerRelease = true;  // as fingers release, need to avoid all new touch senses until maxtouches returns to 0
    resetMsecsElapsed = 0;  // also need to start the gradual return to 0,0
    resetXval = x_val;
    resetYval = y_val;
    resetZval = z_val;
    maxXYDist = diagPosition(resetXval, resetYval, resetZval);
    remainingXYDist = diagPosition(x_val, y_val, z_val); // distance remaining to travel on the diagonal in midi, given current position

    } else {  // if less than 3 fingers registered....
      // get just the coordinates of the first touch
      // each vertical / horiz has a location and size 
      // (location goes from 0 to 1792, size depends on how big my finger is)

      // reset remaining XY distance if there was still any remaining
      remainingXYDist = 0;
      maxXYDist = 0;
      resetMsecsElapsed = 0;  // this is a mess rn

      x_val = (127 * xPos) / 1792;
      y_val = (127 * yPos) / 1792;
      z_val = fmin(127, (127 * zPos) / max_finger_depth);

    }
    usbMIDI.sendControlChange(x_controller, x_val, 1);
    usbMIDI.sendControlChange(y_controller, y_val, 1);
    usbMIDI.sendControlChange(z_controller, z_val, 1);

    Serial.print("midi coords: (");
    Serial.print(x_val);
    Serial.print(",");
    Serial.print(y_val);
    Serial.print(",");
    Serial.print(z_val);
    Serial.print(") \n");
    touchActive = true;
  }

  // otherwise three finger release is still in progress and any touches will not be registered. midi will be 0,0
 
}

 