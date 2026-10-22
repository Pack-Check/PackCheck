import type { Metadata } from 'next'
import { Geist, Geist_Mono } from 'next/font/google'
import { Inter } from 'next/font/google'
import { Analytics } from '@vercel/analytics/next'
import './globals.css'
import { Toaster } from "@/components/ui/sonner"
import { AuthProvider } from '@/context/AuthContext'
import { ThemeProvider } from '@/components/theme-provider'
import { ThemeContextProvider } from '@/context/ThemeContext'
import Navbar from '@/components/layout/Navbar'
import Footer from '@/components/layout/Footer'

const inter = Inter({ 
  subsets: ["latin"], 
  variable: "--font-inter",
  weight: ['300', '400', '500', '600', '700']
});
const geist = Geist({ subsets: ["latin"], variable: "--font-geist-sans" });
const geistMono = Geist_Mono({ subsets: ["latin"], variable: "--font-geist-mono" });

export const metadata: Metadata = {
  title: 'PackCheck — Luxury Hospitality Operations Platform',
  description: 'Enterprise hotel fleet intelligence for the world\'s most exclusive properties. Complete operational visibility, zero uncertainty.',
  keywords: ['luxury hotel operations', 'hospitality management platform', 'guest service operations', 'hotel accountability', 'operational intelligence'],
  openGraph: {
    title: 'PackCheck — Luxury Hospitality Operations Platform',
    description: 'Enterprise hotel fleet intelligence for the world\'s most exclusive properties.',
    type: 'website',
    siteName: 'PackCheck',
    locale: 'en_US',
  },
  twitter: {
    card: 'summary_large_image',
    title: 'PackCheck — Luxury Hospitality Operations Platform',
    description: 'Enterprise hotel fleet intelligence for the world\'s most exclusive properties.',
  },
}

export default function RootLayout({
  children,
}: Readonly<{
  children: React.ReactNode
}>) {
  return (
    <html lang="en" className="scroll-smooth" suppressHydrationWarning>
      <body className={`${inter.variable} ${geist.variable} ${geistMono.variable} font-sans antialiased`}>
        <ThemeProvider
          attribute="class"
          defaultTheme="light"
          enableSystem={false}
          storageKey="pack-check-theme"
        >
          <ThemeContextProvider>
            <AuthProvider>
              <Navbar />
              {children}  
              <Footer />
            </AuthProvider>

            <Toaster />
          </ThemeContextProvider>
        </ThemeProvider>
        <Analytics />
      </body>
    </html>
  )
}