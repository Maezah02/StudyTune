# StudyTune 📺📚

## About

StudyTune is a study timer designed to help students stay focused and accountable during study sessions. It is an extension of my previous project, Focus & Brew. I wanted to create something that not only helps me manage my study time but also encourages me to stay at my desk and away from my phone.

The device uses presence detection and a phone detection system to keep track of study sessions. It also uses AI and real-time weather information to suggest activities during study breaks. The design is inspired by a retro television, with a character on the screen that changes its expressions based on different study states.

## Demo

[StudyTune Demo](DEMO_LINK)

## Materials Needed

- LILYGO ESP32 T-Display
- Ultrasonic sensor
- Push button
- Breadboard
- Jumper wires
- USB cable
- 3D-printed enclosure
- Wi-Fi connection

## How to Make It

1. Connect the ultrasonic sensor and phone detection button to the ESP32.
2. Download the Arduino code from this repository and open it in the Arduino IDE.
3. Install the required Arduino libraries.
4. Set up a Cloudflare Worker and store your Gemini API key as a secret named `GEMINI_API_KEY`.
5. Update the Arduino code with your Wi-Fi information and Cloudflare Worker URL.
6. Upload the code to your ESP32.
7. Print the enclosure and assemble the device.

## How to Use It

- **Study time:** Start a study session using the device.
- **Phone detection:** Place your phone inside the phone slot.
- **Presence detection:** Stay within the sensor's detection range during study sessions.
- **Break time:** Take scheduled breaks between study sessions.
- **AI recommendations:** Get activity suggestions based on the current weather, temperature, and break duration.

## More Information

Visit my [blog](https://maria-meets-hardware.mta2152.chatgpt.site/projects/final-project) to learn more about the design process of StudyTune.
