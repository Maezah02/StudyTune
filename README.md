# StudyTune 📺📚

## About

StudyTune is a study timer designed to help students stay focused and accountable. It is an extension of my previous project, Focus & Brew. I wanted to create something that encourages me to stay at my desk and away from my phone while studying.

The device uses presence and phone detection, along with AI and real-time weather information to suggest break activities. The enclosure is inspired by a retro television.

## Demo

![StudyTune Demo](studytune-demo.gif)

## Materials Needed

- LILYGO ESP32 T-Display
- Ultrasonic sensor
- Push button
- Breadboard
- Jumper wires
- USB cable
- 3D-printed enclosure
- Wi-Fi connection

## Circuit Diagram

<p align="center">
  <img src="StudyTuneCuircit.png" alt="StudyTune Circuit Diagram" width="500">
</p>

## How to Make It

1. Connect the components to the ESP32 as shown in the circuit diagram.
2. Download the Arduino code and open it in the Arduino IDE.
3. Install the required Arduino libraries.
4. Create a Gemini API key using Google AI Studio.
5. Set up a Cloudflare Worker using the provided code and add your API key as a secret named `GEMINI_API_KEY`.
6. Replace the Wi-Fi name, password, and Cloudflare Worker URL placeholders in the Arduino code with your own information.
7. Upload the code to your ESP32.
8. Print the enclosure and assemble the device.

## How to Use It

- Place your phone inside the phone slot and start a study session.
- Stay at your desk during the study session.
- Take scheduled breaks between study sessions.
- Use the AI-generated activity recommendations to make the most of your breaks.

## More Information

Visit my [blog](https://maria-meets-hardware.mta2152.chatgpt.site/projects/final-project) to learn more about the design process of StudyTune.
