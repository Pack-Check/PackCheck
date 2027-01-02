package com.hotel.packcheck;

import com.google.firebase.FirebaseApp;
import com.hotel.packcheck.telemetry.mqtt.MqttConnection;
import com.hotel.packcheck.telemetry.firebase.FirebaseRealtimeService;
import org.junit.jupiter.api.Test;
import org.springframework.boot.test.context.SpringBootTest;
import org.springframework.test.context.bean.override.mockito.MockitoBean;

@SpringBootTest(properties = {
		"DB_URL=jdbc:h2:mem:packcheck;DB_CLOSE_DELAY=-1",
		"DB_USERNAME=sa",
		"DB_PASSWORD=",
		"spring.datasource.driver-class-name=org.h2.Driver",
		"spring.jpa.hibernate.ddl-auto=create-drop",
		"spring.flyway.enabled=false",
		"GOOGLE_CLIENT_ID=test-client-id",
		"GOOGLE_CLIENT_SECRET=test-client-secret",
		"FIREBASE_DATABASE_URL=https://test.firebaseio.com",
		"FIREBASE_CREDENTIALS_PATH=test-service-account.json",
		"MQTT_BROKER=localhost",
		"MQTT_USERNAME=packcheck-backend-test",
		"MQTT_PASSWORD=dedicated-test-password",
		"JWT_SECRET=PackCheckTestSecretKeyMustBeAtLeast32BytesLong",
		"JWT_EXPIRATION=86400000"
})
class PackcheckApplicationTest {

	@MockitoBean
	FirebaseApp firebaseApp;

	@MockitoBean
	FirebaseRealtimeService firebaseRealtimeService;

	@MockitoBean
	MqttConnection mqttConnection;

	@Test
	void contextLoads() {
	}

}
