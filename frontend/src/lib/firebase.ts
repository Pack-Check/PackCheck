import { initializeApp } from "firebase/app";
import { getDatabase } from "firebase/database";

const firebaseConfig = {
  apiKey: "AIzaSyDra8i18DUJvXOIhdx7YrM5sU20-TV9TxM",
  authDomain: "packcheck-3268f.firebaseapp.com",
  databaseURL: "https://packcheck-3268f-default-rtdb.asia-southeast1.firebasedatabase.app",
  projectId: "packcheck-3268f",
  storageBucket: "packcheck-3268f.firebasestorage.app",
  messagingSenderId: "330796291475",
  appId: "1:330796291475:web:18925301ae9793802ac466",
  measurementId: "G-PNX5628V8G"
};

const app = initializeApp(firebaseConfig);
export const rtdb = getDatabase(app);
