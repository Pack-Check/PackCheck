import type { Metadata } from 'next'
import { Analytics } from '@vercel/analytics/next'
import './globals.css'
import { Toaster } from "@/components/ui/sonner"
import { AuthProvider } from '@/context/AuthContext'
import { ThemeProvider } from '@/components/theme-provider'
import { ThemeContextProvider } from '@/context/ThemeContext'
import Navbar from '@/components/layout/Navbar'
import Footer from '@/components/layout/Footer'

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
      <body className="font-sans antialiased">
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