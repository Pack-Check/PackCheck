"use client";

import { useState } from "react";
import { Eye, EyeOff } from "lucide-react";
import { cn } from "@/lib/utils";
import { toast } from "sonner";
import { motion, AnimatePresence } from "framer-motion";
import { API_BASE_URL } from "@/lib/apiConfig";

interface RegisterFormProps {
  onSuccess: () => void;
}

interface FieldProps {
  label: string;
  name: string;
  value: string;
  onChange: (value: string, name: string) => void;
  type?: "text" | "number";
  autoComplete?: string;
  error?: string;
}

const inputCn = (hasError: boolean) =>
  cn(
    "w-full border px-4 py-3 text-sm transition-all duration-300 rounded-none focus:outline-none",
    hasError ? "" : ""
  );

function Field({ label, name, value, onChange, type = "text", autoComplete = "off", error }: FieldProps) {
  return (
    <div className="space-y-1.5 group">
      <div className="flex justify-between items-baseline">
        <label className="text-[9px] font-sans font-semibold uppercase tracking-[0.22em] transition-colors duration-300" style={{ color: "var(--lux-text-muted)" }}>
          {label}
        </label>
        {error && (
          <span className="text-[10px] font-sans tracking-wide font-light" style={{ color: "var(--lux-amber)" }}>
            {error}
          </span>
        )}
      </div>
      <div className="relative">
        <input
          type={type}
          name={name}
          value={value}
          onChange={(e) => onChange(e.target.value, name)}
          className={inputCn(!!error)}
          style={{
            backgroundColor: "transparent",
            borderColor: error ? "var(--lux-amber)" : "var(--lux-border)",
            color: "var(--lux-text-primary)",
          }}
          autoComplete={autoComplete}
        />
        <div
          className="absolute bottom-0 left-0 h-px w-0 group-focus-within:w-full transition-all duration-500 ease-out"
          style={{ backgroundColor: error ? "var(--lux-amber)" : "var(--lux-gold)" }}
        />
      </div>
    </div>
  );
}

export default function RegisterForm({ onSuccess }: RegisterFormProps) {
  const [step, setStep] = useState<1 | 2>(1);

  // Admin Profile
  const [fullName, setFullName] = useState("");
  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [confirmPassword, setConfirmPassword] = useState("");
  const [showPassword, setShowPassword] = useState(false);
  const [showConfirmPassword, setShowConfirmPassword] = useState(false);

  // Hotel Profile
  const [hotelName, setHotelName] = useState("");
  const [country, setCountry] = useState("");
  const [state, setState] = useState("");
  const [city, setCity] = useState("");
  const [postalCode, setPostalCode] = useState("");
  const [numberOfFloors, setNumberOfFloors] = useState("");

  const [errors, setErrors] = useState<{ [key: string]: string }>({});
  const [statusText, setStatusText] = useState("");
  const [isProvisioning, setIsProvisioning] = useState(false);

  const handleFieldChange = (value: string, name: string) => {
    switch (name) {
      case "fullName": setFullName(value); break;
      case "email": setEmail(value); break;
      case "hotelName": setHotelName(value); break;
      case "country": setCountry(value); break;
      case "state": setState(value); break;
      case "city": setCity(value); break;
      case "postalCode": setPostalCode(value); break;
      case "numberOfFloors": setNumberOfFloors(value); break;
    }
    if (errors[name]) setErrors({ ...errors, [name]: undefined });
  };

  const validateStep1 = () => {
    const tempErrors: { [key: string]: string } = {};
    if (!fullName) tempErrors.fullName = "Full name is required";
    else if (fullName.trim().split(" ").length < 2) tempErrors.fullName = "Please enter your first and last name";

    if (!email) tempErrors.email = "Email address is required";
    else if (!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(email)) tempErrors.email = "Please enter a valid email address";

    if (!password) tempErrors.password = "Password is required";
    else if (password.length < 8) tempErrors.password = "Password must be at least 8 characters";

    if (!confirmPassword) tempErrors.confirmPassword = "Please confirm your password";
    else if (confirmPassword !== password) tempErrors.confirmPassword = "Passwords do not match";

    setErrors(tempErrors);
    return Object.keys(tempErrors).length === 0;
  };

  const validateStep2 = () => {
    const tempErrors: { [key: string]: string } = {};
    if (!hotelName.trim()) tempErrors.hotelName = "Hotel name is required";
    if (!country.trim()) tempErrors.country = "Country is required";
    if (!state.trim()) tempErrors.state = "State is required";
    if (!city.trim()) tempErrors.city = "City is required";
    if (!postalCode.trim()) tempErrors.postalCode = "Postal code is required";
    const floors = parseInt(numberOfFloors, 10);
    if (!floors || floors < 1 || floors > 100) tempErrors.numberOfFloors = "Enter a valid number of floors (1-100)";

    setErrors(tempErrors);
    return Object.keys(tempErrors).length === 0;
  };

  const handleNext = () => {
    if (validateStep1()) setStep(2);
  };

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!validateStep2()) return;

    setIsProvisioning(true);
    setErrors({});
    setStatusText("Registering property and admin profile...");

    try {
      const payload = {
        adminName: fullName.trim(),
        adminEmail: email.trim(),
        adminPassword: password,
        hotelName: hotelName.trim(),
        country: country.trim(),
        state: state.trim(),
        city: city.trim(),
        postalCode: postalCode.trim(),
        numberOfFloors: parseInt(numberOfFloors, 10)
      };

      const response = await fetch(`${API_BASE_URL}/packcheck/configuration`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload)
      });

      if (response.ok) {
        toast.success("Registration Successful", {
          description: "Your property has been successfully registered. Please log in.",
          className: "lux-toast-success",
        });
        onSuccess();
      } else {
        const errorData = await response.json().catch(() => null);
        setErrors({ general: errorData?.message || "Registration failed. Please try again." });
      }
    } catch (error) {
      setErrors({ general: "Unable to connect to the server." });
    } finally {
      setIsProvisioning(false);
    }
  };

  return (
    <div className="w-full flex flex-col">
      {isProvisioning ? (
        <div className="flex flex-col items-center justify-center py-20 text-center space-y-7">
          <div className="relative w-11 h-11 flex items-center justify-center">
            <div className="absolute inset-0 border rounded-full" style={{ borderColor: "var(--lux-gold)", opacity: 0.1 }} />
            <div className="absolute inset-0 border-t rounded-full animate-spin" style={{ borderColor: "var(--lux-gold)", opacity: 0.7, animationDuration: "2.2s" }} />
            <div className="w-1.5 h-1.5 rounded-full" style={{ backgroundColor: "var(--lux-gold)" }} />
          </div>
          <div className="space-y-2">
            <p className="text-[9px] font-sans tracking-[0.26em] uppercase font-semibold" style={{ color: "var(--lux-gold)" }}>Profile Creation</p>
            <p className="text-[11px] font-sans tracking-wide max-w-[200px] leading-relaxed font-light" style={{ color: "var(--lux-text-muted)" }}>{statusText}</p>
          </div>
        </div>
      ) : (
        <form onSubmit={(e) => { e.preventDefault(); if (step === 2) handleSubmit(e); }} className="space-y-4">
          {errors.general && (
            <div className="p-3.5 border text-[11px] font-sans tracking-wide font-light" style={{ backgroundColor: "var(--lux-red-bg)", borderColor: "var(--lux-red-border)", color: "var(--lux-red)" }}>
              {errors.general}
            </div>
          )}

          <AnimatePresence mode="wait">
            {step === 1 && (
              <motion.div key="step1" initial={{ opacity: 0, x: -10 }} animate={{ opacity: 1, x: 0 }} exit={{ opacity: 0, x: 10 }} className="space-y-4">
                <Field label="Full Name" name="fullName" value={fullName} onChange={handleFieldChange} autoComplete="name" error={errors.fullName} />
                <Field label="Email Address" name="email" value={email} onChange={handleFieldChange} autoComplete="email" error={errors.email} />

                {/* Password Fields */}
                <div className="space-y-1.5 group">
                  <div className="flex justify-between items-baseline">
                    <label className="text-[9px] font-sans font-semibold uppercase tracking-[0.22em] transition-colors duration-300" style={{ color: "var(--lux-text-muted)" }}>Password</label>
                    {errors.password && <span className="text-[10px] font-sans tracking-wide font-light" style={{ color: "var(--lux-amber)" }}>{errors.password}</span>}
                  </div>
                  <div className="relative">
                    <input type={showPassword ? "text" : "password"} value={password} onChange={(e) => { setPassword(e.target.value); if (errors.password) setErrors({ ...errors, password: undefined }); }} className={inputCn(!!errors.password)} style={{ backgroundColor: "transparent", borderColor: errors.password ? "var(--lux-amber)" : "var(--lux-border)", color: "var(--lux-text-primary)" }} autoComplete="new-password" />
                    <button type="button" onClick={() => setShowPassword(!showPassword)} className="absolute right-4 top-1/2 -translate-y-1/2 transition-colors duration-300 cursor-pointer" style={{ color: "var(--lux-text-muted)" }}>
                      {showPassword ? <EyeOff size={15} strokeWidth={1.5} /> : <Eye size={15} strokeWidth={1.5} />}
                    </button>
                    <div className="absolute bottom-0 left-0 h-px w-0 group-focus-within:w-full transition-all duration-500 ease-out" style={{ backgroundColor: errors.password ? "var(--lux-amber)" : "var(--lux-gold)" }} />
                  </div>
                </div>

                <div className="space-y-1.5 group">
                  <div className="flex justify-between items-baseline">
                    <label className="text-[9px] font-sans font-semibold uppercase tracking-[0.22em] transition-colors duration-300" style={{ color: "var(--lux-text-muted)" }}>Confirm Password</label>
                    {errors.confirmPassword && <span className="text-[10px] font-sans tracking-wide font-light" style={{ color: "var(--lux-amber)" }}>{errors.confirmPassword}</span>}
                  </div>
                  <div className="relative">
                    <input type={showConfirmPassword ? "text" : "password"} value={confirmPassword} onChange={(e) => { setConfirmPassword(e.target.value); if (errors.confirmPassword) setErrors({ ...errors, confirmPassword: undefined }); }} className={inputCn(!!errors.confirmPassword)} style={{ backgroundColor: "transparent", borderColor: errors.confirmPassword ? "var(--lux-amber)" : "var(--lux-border)", color: "var(--lux-text-primary)" }} autoComplete="new-password" />
                    <button type="button" onClick={() => setShowConfirmPassword(!showConfirmPassword)} className="absolute right-4 top-1/2 -translate-y-1/2 transition-colors duration-300 cursor-pointer" style={{ color: "var(--lux-text-muted)" }}>
                      {showConfirmPassword ? <EyeOff size={15} strokeWidth={1.5} /> : <Eye size={15} strokeWidth={1.5} />}
                    </button>
                    <div className="absolute bottom-0 left-0 h-px w-0 group-focus-within:w-full transition-all duration-500 ease-out" style={{ backgroundColor: errors.confirmPassword ? "var(--lux-amber)" : "var(--lux-gold)" }} />
                  </div>
                </div>

                <div className="pt-4 space-y-4">
                  <button type="button" onClick={handleNext} className="group relative w-full py-4 text-[10px] uppercase tracking-[0.3em] font-bold transition-all duration-300 overflow-hidden cursor-pointer rounded-none" style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)" }}>
                    <span className="relative z-10 font-sans">Continue to Hotel Setup</span>
                    <div className="absolute inset-0 opacity-20" style={{ background: "linear-gradient(to right, transparent, rgba(255,255,255,0.3), transparent)" }} />
                  </button>
                </div>
              </motion.div>
            )}

            {step === 2 && (
              <motion.div key="step2" initial={{ opacity: 0, x: -10 }} animate={{ opacity: 1, x: 0 }} exit={{ opacity: 0, x: 10 }} className="space-y-4">
                <Field label="Hotel Name" name="hotelName" value={hotelName} onChange={handleFieldChange} error={errors.hotelName} />
                <div className="grid grid-cols-2 gap-4">
                  <Field label="Country" name="country" value={country} onChange={handleFieldChange} error={errors.country} />
                  <Field label="State" name="state" value={state} onChange={handleFieldChange} error={errors.state} />
                </div>
                <div className="grid grid-cols-2 gap-4">
                  <Field label="City" name="city" value={city} onChange={handleFieldChange} error={errors.city} />
                  <Field label="Postal Code" name="postalCode" value={postalCode} onChange={handleFieldChange} error={errors.postalCode} />
                </div>
                <Field label="Number of Floors" name="numberOfFloors" value={numberOfFloors} onChange={handleFieldChange} type="number" error={errors.numberOfFloors} />

                <div className="pt-4 flex gap-4">
                  <button type="button" onClick={() => setStep(1)} className="group relative w-1/3 py-4 text-[10px] uppercase tracking-[0.3em] font-bold transition-all duration-300 overflow-hidden cursor-pointer rounded-none border border-current" style={{ color: "var(--lux-gold)" }}>
                    <span className="relative z-10 font-sans">Back</span>
                  </button>
                  <button type="button" onClick={handleSubmit} className="group relative w-2/3 py-4 text-[10px] uppercase tracking-[0.3em] font-bold transition-all duration-300 overflow-hidden cursor-pointer rounded-none" style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)" }}>
                    <span className="relative z-10 font-sans">Register Hotel</span>
                    <div className="absolute inset-0 opacity-20" style={{ background: "linear-gradient(to right, transparent, rgba(255,255,255,0.3), transparent)" }} />
                  </button>
                </div>
              </motion.div>
            )}
          </AnimatePresence>
        </form>
      )}
    </div>
  );
}