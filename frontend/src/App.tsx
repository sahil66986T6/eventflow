import React from 'react';
import { BrowserRouter, Navigate, Route, Routes } from 'react-router-dom';
import { AuthProvider, getDashboardPath, useAuth } from './context/AuthContext';
import { ThemeProvider } from './context/ThemeContext';
import { ToastProvider } from './context/ToastContext';
import { Layout } from './components/Layout';
import { LoginPage } from './pages/LoginPage';
import { RegisterPage } from './pages/RegisterPage';
import { NotFoundPage } from './pages/NotFoundPage';
import { AdminDashboard } from './pages/AdminDashboard';
import { OrganizerDashboard } from './pages/OrganizerDashboard';
import { AttendeeDashboard } from './pages/AttendeeDashboard';
import { StaffDashboard } from './pages/StaffDashboard';
import { BrowseEventsPage } from './pages/BrowseEventsPage';
import { EventDetailsPage } from './pages/EventDetailsPage';
import { CreateEditEventPage } from './pages/CreateEditEventPage';
import { MyRegistrationsPage } from './pages/MyRegistrationsPage';
import { MyTicketsPage } from './pages/MyTicketsPage';
import { VenuesPage } from './pages/VenuesPage';
import { CalendarPage } from './pages/CalendarPage';
import { CheckInPage } from './pages/CheckInPage';
import { AnalyticsPage } from './pages/AnalyticsPage';
import { NotificationsPage } from './pages/NotificationsPage';
import { RecommendationsPage } from './pages/RecommendationsPage';
import { UserManagementPage } from './pages/UserManagementPage';
import { AuditLogsPage } from './pages/AuditLogsPage';
import { ProfileSettingsPage } from './pages/ProfileSettingsPage';
import { Role } from './types';

const ProtectedRoute: React.FC<{ roles?: Role[]; children: React.ReactElement }> = ({ roles, children }) => {
  const { user, loading } = useAuth();
  if (loading) {
    return <div className="min-h-screen flex items-center justify-center text-sm text-slate-500">Loading EventFlow...</div>;
  }
  if (!user) return <Navigate to="/login" replace />;
  if (roles && !roles.includes(user.role)) {
    return <Navigate to={getDashboardPath(user.role)} replace />;
  }
  return children;
};

const RootRedirect: React.FC = () => {
  const { user, loading } = useAuth();
  if (loading) return null;
  return <Navigate to={user ? getDashboardPath(user.role) : '/login'} replace />;
};

export const App: React.FC = () => {
  return (
    <ThemeProvider>
      <ToastProvider>
        <AuthProvider>
          <BrowserRouter>
            <Routes>
              <Route path="/" element={<RootRedirect />} />
              <Route path="/login" element={<LoginPage />} />
              <Route path="/register" element={<RegisterPage />} />

              <Route
                element={
                  <ProtectedRoute>
                    <Layout />
                  </ProtectedRoute>
                }
              >
                <Route path="/admin" element={<ProtectedRoute roles={['ADMIN']}><AdminDashboard /></ProtectedRoute>} />
                <Route path="/organizer" element={<ProtectedRoute roles={['ORGANIZER', 'ADMIN']}><OrganizerDashboard /></ProtectedRoute>} />
                <Route path="/attendee" element={<ProtectedRoute roles={['ATTENDEE', 'ADMIN']}><AttendeeDashboard /></ProtectedRoute>} />
                <Route path="/staff" element={<ProtectedRoute roles={['STAFF', 'ADMIN']}><StaffDashboard /></ProtectedRoute>} />

                <Route path="/events" element={<BrowseEventsPage />} />
                <Route path="/events/create" element={<ProtectedRoute roles={['ADMIN', 'ORGANIZER']}><CreateEditEventPage /></ProtectedRoute>} />
                <Route path="/events/:id" element={<EventDetailsPage />} />
                <Route path="/events/:id/edit" element={<ProtectedRoute roles={['ADMIN', 'ORGANIZER']}><CreateEditEventPage /></ProtectedRoute>} />

                <Route path="/registrations" element={<MyRegistrationsPage />} />
                <Route path="/tickets" element={<MyTicketsPage />} />
                <Route path="/venues" element={<ProtectedRoute roles={['ADMIN', 'ORGANIZER']}><VenuesPage /></ProtectedRoute>} />
                <Route path="/calendar" element={<CalendarPage />} />
                <Route path="/checkin" element={<ProtectedRoute roles={['ADMIN', 'ORGANIZER', 'STAFF']}><CheckInPage /></ProtectedRoute>} />
                <Route path="/analytics" element={<ProtectedRoute roles={['ADMIN', 'ORGANIZER', 'STAFF']}><AnalyticsPage /></ProtectedRoute>} />
                <Route path="/notifications" element={<NotificationsPage />} />
                <Route path="/recommendations" element={<RecommendationsPage />} />
                <Route path="/admin/users" element={<ProtectedRoute roles={['ADMIN']}><UserManagementPage /></ProtectedRoute>} />
                <Route path="/admin/audit-logs" element={<ProtectedRoute roles={['ADMIN']}><AuditLogsPage /></ProtectedRoute>} />
                <Route path="/profile" element={<ProfileSettingsPage />} />
              </Route>

              <Route path="*" element={<NotFoundPage />} />
            </Routes>
          </BrowserRouter>
        </AuthProvider>
      </ToastProvider>
    </ThemeProvider>
  );
};

export default App;
