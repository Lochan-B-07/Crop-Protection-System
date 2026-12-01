<mark>2020 IEEE International Students' Conference on Electrical, Electronics and Computer Science</mark> 

# Design and Implementation of Junction Boxes for Preventing Animal Attacks in Farms 

Rajesh Kannan Megalingam, Gautham P Krishnan, Kondreddy Tanigundala, Sreejith S Pai, Kavya K Sajan, Amal Sujith, Naveen Samudrala Department of Electronics and Communication Engineering, Amrita Vishwa Vidyapeetham, Amritapuri, India rajeshkannan@ieee.org, gauthampkrishnan@ieee.org, nanireddyofficial@gmail.com, sreejithspai44@gmail.com, kavyaksajan@gmail.com, 

amalsujith777@gmail.com,  samudralanaveen37@gmail.com 

**_Abstract_** — **One of the most common obstacles faced in agricultural sector is the damage afflicted by wild animals. A trivial conflict, yet it has been a constant war since time immemorial between humans and the wild animal intruders. Several solutions have come up till date to tackle this problem. Since the world takes huge steps every day in technological innovations, it is crucial that a technological solution is implemented in a wide range so as to maintain for the future. It is also important to bear in mind the state of the natural resources available for human consumption. Hence, the implementation of solutions that are sustainable to the environment is essential. This paper proposes a sustainable technological system as a solution. This paper will explain in detail the proper working of an intelligent system that can be used to prevent crop damage due to wild animal attacks.** 

### **_Index Terms_ —crop protection, IoT, animal attacks.** 

## I. INTRODUCTION 

The existence of human life is solely dependent on the agricultural sector. Every step that our race takes forward, technologically or intellectually, is fueled by this vast sector. After the humans started practicing agriculture some 10,000 years ago, the need of the hour was to protect, in any way possible, the time and energy spent in the efforts to cultivate food and produce the fabric. This need is further established with the ever-increasing population as well as the subsequent exponential increase in demand. Human-animal conflicts are arising due to the diminution of the natural resources and habitats as a direct result of the rise of encroachment, poaching, urbanization, and industrialization. As a result of this, the loss in yield of crops due to animal attacks has been on a steady rise in the past few years. In today’s digital age, the use of technology in even the subtle aspects of life is becoming more and more common. When it comes to agriculture, the term ‘smart agriculture’ is on-trend. This encompasses the installation of a controlled environment wherein the conditions affecting the crops are flexible with respect to the desired proportion. As the population will inevitably increase as the years go on, the challenge of food security will acquire more prominence and need for an immediate answer. The only logical solution is to invest in technology as the digital revolution has already made great headway. Even though agriculture is a vast sector, the average farmer is finding it difficult to invest in technologybased solutions to prevent the loss in yield, especially for security purposes. Hence, the need for a cost-efficient and affordable system is ever increasing. The use of simple 

sensors and implementation of IoT technology makes this system apt for such situations. 

The system implements IoT technology. It makes use of four junction boxes that are central to the system architecture. The junction boxes contain all the necessary components required to implement the system functions. The XBee module is used to enable the communication between the junction boxes with respect to the data sensed and collected. Each box hosts either two lasers or two LDR sensors. The boxes that contain the lasers produces light directed to an adjacent box which contains the LDR sensor. The GSM module is incorporated in the system to send a message to the farmer when the system is triggered. This way, the farmer can be aware of the situation at his/her farm regardless of where they are currently situated. 

## II. MOTIVATION 

The attack of wild animals on crops is one of the major problems faced by the farmers. The attack of wild animals can bring in the destruction of the crops and hence create a huge loss to the respective farmers. This indeed has brought a necessity around the globe to implement technological advancements in the agricultural sector. So, making them more aware of these technologies like IoT, precision farming will help them in taking care of the crops more securely. This in turn can result in an increase in the yield of the crops. Implementing such technologies in farming can increase the overall income of the farmer, hence improving their livelihood and standard of living. 

Our team conducted a survey in a village Seetharamapuram, Ongole, in Prakasam Dist. of Andhra Pradesh. According to our survey we came to know that the farmers are having a loss of about 60% of the total yield. And this loss is mainly due to destruction of crops caused by Wild Boar attacks. So, we came up with an idea which helped the farmers to protect their crops from these attacks. The idea we proposed is a technological solution which uses Internet of Things (IoT). 

## III. RELATED WORKS 

The author of research paper [1] makes use of IoT technology and GSM modules along with various sensors for monitoring different parameters. The parameters include soil light intensity, moisture, pH level, temperature and humidity. 

<mark>978-1-7281-4862-5/20/$31.00 ©2020 IEEE</mark> 

Authorized licensed use limited to: Amrita School Of Engineering - Kollam. Downloaded on September 14,2026 at 13:50:56 UTC from IEEE Xplore.  Restrictions apply. 

The device uses GSM module to send messages to the farmer. A system which uses IoT technology with the help of Wi-Fi modules is explained in paper [2]. It detects the changes in the outdoor farm conditions using various sensors such as light intensity, humidity, moisture, temperature, and depending on the requirement it can also control the watering system along with roofing. The paper [3] proposes a system which works on the basis of Wireless network module (ZigBee) and embedded systems technology. The system uses the S3C2440 microprocessor with the ARM920T core along with various temperatures, humidity sensors and light intensity sensors to detect the variation in the plant’s environment. With the sensor data, the respective actuators intelligently control the greenhouse fans, lights and irrigation equipment. In the author of research paper [4] talks about a system which uses temperature sensor ( <mark>TMP007), humidity sensor (HDC1010, MT9D111)</mark> to sense and collect all the data. After the data is sensed it is then transmitted to the user/farmer by using Wi-Fi and GPRS. The system also captures images of the field for future references. This research paper [5] is about an IoT enabled agricultural monitoring system that collects the data from the water level sensor, temperature sensor (LM35), and humidity sensor and stores it in a database. A web application is used to plot the data points in order to monitor it. A sensor interfaced system along with Wi-Fi modules and GSM was proposed in research paper [6]. The system is controlled using an Arduino which takes the input data from the sensors and then controls the motor pump devices. The system prevents the crops from spoiling during the rain and recycles the rainwater which is useful for irrigation. The proposed system in the paper [7] is based on IoT technology which is controlled using an Arduino. The system uses Wi-Fi modules along with GSM and WSN incorporated with a software application which has a predefined irrigation system based on seasonal changes. The system controls the irrigation with the help of various sensors which detects the changes in the climate. 

The authors of paper [8] proposes a system which is a closed system consisting of WSN (Wireless sensor network), sensor units, web server, and web application. The system monitors and controls the parameters such as humidity and temperature by using lights, fans with the help of relays. In the paper [9] they have proposed an IoT enabled system that is connected through LoRa wireless network. The system collects data from the soil sensors which are connected by using LoRa wireless network and a message is sent using <mark>3G/GPRS</mark> . A system which is capable for identification of rodents in grain stores is seen in research paper [10]. The PIR sensor identifies heat signature and it activates the ultrasonic repeller and turns on the webcam. Along with it, the device sends an arbitrary number of notifications (timestamp based) to the user. The system is controlled using a Raspberry Pi. The paper [11], proposes a system which is made by XBee wireless sensor networks, an ARM9 S3C241O chip, temperature sensors, an IBM personal computer with GIS along with a tea farm management and a control system. Temperature sensors 

detects the change in the temperature and the data is recorded and used for analysis. The system controls the fans to protect the tea plants from frost damage. The proposed system in paper [12] has a MSP430F149 ultra-low-power chip is used as the core processor, WH-NB73 NB-IoT module and ZigBee helps for the transmission of data wirelessly. The system senses the variation in the environment and indicates the state of the plants to the user. It is an efficient and lowcost wireless sensor network technique to acquire the temperature, soil moisture, humidity, from various parts of the field is proposed in research paper [13]. The system uses the ESP8266 Wi-Fi Wireless Transceiver Module, Raspberry pi, Relay module to collect data. The system analyses the data and as per the need of crop, controls the irrigation with the help of motor pump. The authors of the paper [14] proposed a solution on precision farming of potato plant. The system uses MTS400 that contains sensors for measuring relative humidity, temperature, light intensity, and barometric pressure.  These are placed all across the field to detect the various changes in the climate and soil parameters. The data is stored and then passed through the gateway, which is then transmitted to the user’s mobile. A system monitors and controls the function of sensors using RN4870U-V/RM118 low power Bluetooth energy module and LPWAN communication modules is explained in research paper [15]. The system can also work through wired communication method using Arduino and a MQTT communication protocol, which is dedicated to IoT. The data is acquired using various sensors like moisture sensors, C02 sensor and is reported to the user. 

## IV. DESIGN AND EXPERIMENT 



<!-- Start of picture text -->
Va Vi/ \\\<br><!-- End of picture text -->

Figure 1. Components inside junction box 

A brief schematic of the whole junction box is shown in figure 1. It contains all the main components that make up the junction box. A detailed elaboration of the components in the junction box is listed below. 

## _A. Laser_ 

Laser Light Pointer: The laser used has a brightness range from 1100-13000MCD and the range of the laser is 100m200m. The input voltage is 4.5 and power rating is 20-35mA. The laser wavelength is around 650nm. The color of the laser light emitted is red. 

<mark>SCEECS 2020</mark> 

Authorized licensed use limited to: Amrita School Of Engineering - Kollam. Downloaded on September 14,2026 at 13:50:56 UTC from IEEE Xplore.  Restrictions apply. 

## _B. MCU (Microcontroller Unit)_ 

<mark>The microcontroller unit used here is Arduino which has</mark> 14 Digital I/O Pins. Out of these 6 pins work as PWM output while another 6 acts as analog Input Pins. The unit has a value of 40mA as DC current per I/O pin and a value of 50mA for 3.3v pin. Its flash memory is of 32kb (ATmega328) (0.5 KB is used by boot-loader, SRAM of 2KB, EEPROM of 1KB). The clock speed is 16MHz. 

## _C. RTC (real-time clock) Module_ 

The module contains a DS1307 real time clock and an Atmel 24C32 EEPROM chip to store data with low power consumption. The working voltage of the module is 5v. It has 1Hz output pin. It has a non-volatile memory of 56 bytes and 4KB of EEPROM. 

The system contains 4 junction boxes placed on the poles at the 4 corners of the field. Among the 4 junction boxes one is configured as the coordinator and rest 3 are configured as routers. This system consists of laser enabled triggering system and LDR is used as the detector. When the system is triggered the LDR value drops below the threshold value previously set in the program. 

## _Stage 2_ 

Once the LDR value drops below the threshold value the communication system enables the XBee placed in each of the corner junction box which uses SSL protocol for communicating it with other XBee. Once the system has triggered the XBee, a message is sent to the rest of the XBee for enabling the light system in each of the poles. 

## _Stage 3_ 

## _D. LDR (Light-Dependent Resistor)_ 

<mark>LDR (Light-Dependent Resistor) is a type of photoresistor which made of semi-conductor material. The main working principle behind the photo-resistor is the variation in conductance with luminance.</mark> 

## _E. XBee_ 

<mark>XBee modules provide a wireless end-point connectivity solution to devices. These modules are based on the IEEE 802.15.4 networking protocol for peer-to-peer as well as fast point-to-multipoint networking. The RF data rate is 250kbps. The range varies from 100ft (30cm) for Indoor (Urban) and 300ft for Outdoor (Line-of-sight). API or AT commands are used for configuration. Frequency band of the module is 2.4GHz. S</mark> erial data rate is in the range of 1200 bps - 250 kbps and the supply voltage ranges from 2.8v to 4.2v. 

## _F. GSM (Global System for Mobile)_ 

<mark>The GSM/GPRS TTL UART Modem, contains a chip which establishes a connection between mobile devices and a GSM/GPRS system . This is built with Dual Band GSM/GPRS engine- SIM900A, working at a frequency of 900MHz to 1800MHz. The Modem consists of a selectable interfacing voltage, which allows to the user to connect 5V as well as 3V3 microcontroller directly. The baud rate can be configured from a range of 9600-115200. The supply voltage ranges from 3.2v to 4.8v.</mark> 



<!-- Start of picture text -->
sentientiBme s age the (—} CommunicatingSTAGE-II with STAGE-I<br>respective farmer. tothe othertriggeredN BOX when Receivingthe values<br><!-- End of picture text -->

Figure 2. Data flow diagram of working of the system 

In Figure 2, the function of the proposed junction boxes is represented by 3 stages. This is elaborated in the form of a data flow diagram. The above-mentioned stages are construed below. 

## _Stage 1_ 

The coordinator Junction box which is placed at one of the four corners contains GSM <mark>(Global System for Mobile communication) which digitizes and compresses data, then sends an alert message along with the count of the number of times the system is triggered to the owner of the field once the entire system is enabled.</mark> 



<!-- Start of picture text -->
. » LASER<br>FIELD ——* LASER BEAM<br>LDR<br>JN BOX-3 JN BOX-4<br><!-- End of picture text -->

Figure 3. System Architecture 

In figure 3, JN BOX refers to the junction box. Each junction box (JN BOX) has an Arduino Uno, a laser transmitter (which is powered using Arduino Uno’ 5v pin), XBEE wireless communication module, and LDR (Light Dependent Resistor along with a resistor). One of the junction boxes contains RTC ( <mark>Real-Time-Clock)</mark> and a GSM ( <mark>Global System for Mobile).</mark> All the components in the junction box are connected to Arduino Uno. The laser is responsible for providing illuminance and LDR (Light Dependent Resistor) acts as a receiver of the illuminance. Each box is arranged in such a way that LDR (Light Dependent Resistor) of one junction box comes along LOS (Line of Sight) of the laser in the other junction box. The junction boxes will be placed in each corner in such a way that the laser transmitter in one junction box and the LDR of the neighboring junction box are in the line of sight. Care should be taken while aligning the laser and the LDR in a straight line. In the above figure 3, JN BOX refers to the junction box. Each junction box (JN BOX) has an Arduino Uno, a laser transmitter (which is powered using Arduino Uno’s 5v pin), XBEE wireless communication module, and LDR (Light Dependent Resistor along with a resistor). One of the junction boxes has GSM and RTC. All the components in the junction box are connected to Arduino Uno (which is used as a microcontroller). The laser is responsible for providing 

<mark>SCEECS 2020</mark> 

Authorized licensed use limited to: Amrita School Of Engineering - Kollam. Downloaded on September 14,2026 at 13:50:56 UTC from IEEE Xplore.  Restrictions apply. 

illuminance and LDR (Light Dependent Resistor) acts as a receiver of the illuminance. Each box is arranged in such a way that LDR (Light Dependent Resistor) of one junction box comes along LOS (Line of Sight) of the laser in the other junction box. The junction boxes will be placed in each corner in such a way that the laser transmitter in one junction box and the LDR of the neighboring junction box are in the line of sight. Care should be taken while aligning the laser and the LDR in a straight line. 



Figure 4.4 Junction boxes built and set up built by us. 



Figure 5. Junction box and laser (closer view) 

Figure 4 depicts the experimental set up of the proposed system which has 4 junction boxes. A closer view of both the laser and junction box are shown in figure 5. 

## V. EXPERIMENTS AND RESULTS 

From the above data we can see that the resistance of LDR gradually decreases with the increase in the intensity of light. In order to verify the above statement, we conducted an experiment with LDR and Laser. 

For the experiment, we set the LDR and laser in the line of sight with varying distances between them. And we obtained the Lux intensity values for different distance. And we also obtained the internal resistance offered by LDR (Light Dependent Resistor) for different intensity. 

A part of the Arduino code is given below: <mark>int voutput1 = analogRead(A5); float voutput=voutput1/204.6; serial.print(voutput1);</mark> float Res=(11000-voutput*2200)/voutput; ----(1) <mark>float Res=pow(voutput1, -1);</mark> 

<mark>serial.print(Res); serial.print(Resistance);</mark> float lumin_int= (pow(Res, (1/-0.8616)))/(pow(10,(5.118/0.8616))); <mark>serial.print</mark> (lumin_int); lumin_int2=65.9*(pow(voutput1,0.352)); <mark>serial.print(luxmin_int2);</mark> 

<mark>The above code reads analog pin values i.e. values from LDR.</mark> These values are used to calculate light dependent resistance from LDR, which in turn is used to calculate lux values from light dependent resistance. There is another way of calculating lux which can be found out using the vout1 values. 

Table 1. Lux values 

|||**Lumino**|**us Intens**|**ity (Lux)**||
|---|---|---|---|---|---|
|**Distance**|**LUX1**|**LUX2**|**LUX3**|**LUX4**|**Average **|
|42.5|1616|1396.4|1288|1010|1338.225|
|50|1597|1462|1302|1030|1360.25|
|75|1578|1420|1325|1065|1365.75|
|125|1635|1388|1340|1148|1409|
|150|1536|1380|1388|1142|1399|
|400|1348|1454|1340|1050|1398|
|500|1260|1420|1280|929|1347.25|
|600|1230|1396|1273|848|1336.75|
|700|1143|1372|1230|905|1337.5|
|800|1087|1288|1273|898|1336.5|
|900|1015|1280|1244|880|1329.75|
|1000|1027|1216|1230|864|1334.25|
|1100|1022|1136|1244|872|1343.5|
|1200|1016|1156|1039|592|1250.75|



The above table 1 displays various values of intensity in accordance to change with distance. We can infer from table that as the distance between the laser and LDR increases the intensity of the projected laser beam decreases. 



<!-- Start of picture text -->
1450<br>1400<br>1350<br>1300<br>1250<br>1200<br>1150<br>Distance (inches)<br>42.5 50 75 125 150 400 500 600 700 800 900 1000 1100<br>Average Lux value (Lux)<br><!-- End of picture text -->

Figure 6. Graph of distance (x-axis) vs lux values (y-axis) 

From the above graph (Fig 6), we can see that the Lux value decreases as the distance increases. So, we can come to a 

<mark>SCEECS 2020</mark> 

Authorized licensed use limited to: Amrita School Of Engineering - Kollam. Downloaded on September 14,2026 at 13:50:56 UTC from IEEE Xplore.  Restrictions apply. 

conclusion from the above experiment that the distance is inversely proportional to the lux values observed by LDR. 

## VI. CONCLUSION 

Agricultural yield can be improved and protected by introducing latest technologies. Laser with a cluster of LDRs is a good idea as the distance between the laser and the LDR is not too large (<200m) and the scattering is also less and has only a slight impact on the values generated by LDR. Another aspect is the communication delay through XBEE, as the distance is not too large the communication delay is also negligible. 

## REFERENCES 

- [1] O. Pandithurai, S. Aishwarya, B. Aparna and K. Kavitha, "Agro-tech: A digital model for monitoring soil and crops using internet of things (IOT)," 2017 Third International Conference on Science Technology Engineering & Management (ICONSTEM), Chennai, 2017, pp. 342346.doi: 10.1109/ICONSTEM.2017.8261306 

- [2] N. Putjaika, S. Phusae, A. Chen-Im, P. Phunchongharn and K. Akkarajitsakul, "A control system in an intelligent farming by using arduino technology," 2016 Fifth ICT International Student Project Conference (ICT-ISPC), Nakhon Pathom, 2016, pp. 53-56.doi: 10.1109/ICT-ISPC.2016.7519234 

- [3] WeiminQiu, Linxi Dong, Fei Wang and Haixia Yan, "Design of intelligent greenhouse environment monitoring system based on ZigBee and embedded technology," 2014 IEEE International Conference on Consumer Electronics - China, Shenzhen, 2014, pp. 1- 3.doi: 10.1109/ICCE-China.2014.7029857 

- [4] S. R. Prathibha, A. Hongal and M. P. Jyothi, "IOT Based Monitoring System in Smart Agriculture," 2017 International Conference on Recent Advances in Electronics and Communication Technology (ICRAECT), Bangalore, 2017, pp. 81-84.doi: 10.1109/ICRAECT.2017.52 

- [5] Dr. Sanjay N. Patil, Madhuri B. Jadhav,"Smart Agriculture Monitoring System Using IOT," International Journal of Advanced Research in 

Computer and Communication Engineering Vol. 8, Issue 4, April 2019doi: 10.17148/IJARCCE.2019.8419 

- [6] A. R. Roselin and A. Jawahar, "Smart agro system using wireless sensor networks," 2017 International Conference on Intelligent Computing and Control Systems (ICICCS), Madurai, 2017, pp. 400403.doi: 10.1109/ICCONS.2017.8250751 

- [7] G. Sushanth and S. Sujatha, "IOT Based Smart Agriculture System," 2018 International Conference on Wireless Communications, Signal Processing and Networking (WiSPNET), Chennai, 2018, pp. 1-4.doi: 10.1109/WiSPNET.2018.8538702 

- [8] Pavithra G, "Intelligent Monitoring Device for Agricultural Greenhouse Using IOT,"Journal of Agricultural Science and Food Research 

- [9] Julia C. Wong, "Designing User-Centered IoT Solutions for SmallScale and Mid-Scale Farmers,” Integrated Design and Management Program on May 11, 2018. 

- [10] T. Baranwal, Nitika and P. K. Pateriya, "Development of IoT based smart security and monitoring devices for agriculture," 2016 6th International Conference - Cloud System and Big Data Engineering (Confluence), Noida, 2016, pp. 597-602.doi: 10.1109/CONFLUENCE.2016.7508189 

- [11] Chen Hong and Zhang Shuhui, "A temperature auto-monitoring and frost prevention real time control system based on a Z-BEE networks for the tea farm," 2012 IEEE Symposium on Electrical & Electronics Engineering (EEESYM), Kuala Lumpur, 2012, pp. 644-647.doi: 10.1109/EEESym.2012.6258741 

- [12] Zhang J., Liu P., Xue W., Rui Z. (2018)" Farmland Intelligent Information Collection System Based on NB-IoT." In: Sun X., Pan Z., Bertino E. (eds) Cloud Computing and Security. ICCCS 2018. Lecture Notes in Computer Science, vol 11067. Springer, Cham. doi:10.1007/978-3-030-00018-9_30 

- [13] T.Vineela, J. NagaHarini, Ch.Kiranmai, G.Harshitha, B.AdiLakshmi, "IoT Based Agriculture Monitoring and Smart Irrigation System Using Raspberry Pi," International Research Journal of Engineering and Technology (IRJET) Volume: 05 Issue: 01 | Jan-2018 

- [14] Abd El-kader SM, Mohammad El-Basioni BM, ‘Precision farming solution in Egypt using the wireless sensor network technology,’ Egyptian Informatics J (2013), doi: 10.1016/j.eij.2013.06.004 

- [15] C. Yoon, M. Huh, S. Kang, J. Park and C. Lee, "Implement smart farm with IoT technology," 2018 20th International Conference on Advanced Communication Technology (ICACT), Chuncheon-si Gangwon-do, Korea (South), 2018, pp. 749-752.doi: 10.23919/ICACT.2018.8323908 

<mark>SCEECS 2020</mark> 

Authorized licensed use limited to: Amrita School Of Engineering - Kollam. Downloaded on September 14,2026 at 13:50:56 UTC from IEEE Xplore.  Restrictions apply. 

