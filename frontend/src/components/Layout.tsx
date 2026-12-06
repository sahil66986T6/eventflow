import React, { useEffect, useState } from 'react';
import { Link, NavLink, Outlet, useNavigate } from 'react-router-dom';
import {
  LayoutDashboard,
  Compass,
  CalendarDays,
  PlusCircle,
  Ticket,
  ClipboardList,
  Building2,
  QrCode,
  BarChart3,
  Bell,
  Sparkles,
  Users,
  ShieldCheck,
  Settings,
  LogOut,
  Sun,
  Moon,
  Menu,
  X,
  Bot,
  Send,
} from 'lucide-react';
import { getDashboardPath, useAuth } from '../context/AuthContext';
import { useTheme } from '../context/ThemeContext';
import { apiFetch } from '../services/api';
import { NotificationItem, Role } from '../types';
import { StatusBadge } from './StatusBadge';

interface NavItem {
  to: string;
  label: string;
  icon: React.FC<{ className?: string }>;
  roles: Role[];
}

export const Layout: React.FC = () => {
  const { user, logout } = useAuth();
  const { dark, toggleTheme } = useTheme();
  const navigate = useNavigate();

  const [mobileOpen, setMobileOpen] = useState(false);
  const [notifOpen, setNotifOpen] = useState(false);
  const [notifs, setNotifs] = useState<NotificationItem[]>([]);
  const [unreadCount, setUnreadCount] = useState(0);

  // AI Assistant state
  const [aiOpen, setAiOpen] = useState(false);
  const [aiInput, setAiInput] = useState('');
  const [aiLoading, setAiLoading] = useState(false);
  const [aiMessages, setAiMessages] = useState<{ from: 'user' | 'bot'; text: string }[]>([
    { from: 'bot', text: 'Hi! I am EventFlow AI. Ask me about upcoming events, active promo codes, or venue availability.' },
  ]);

  const loadNotifs = async () => {
    try {
      const res = await apiFetch<{ notifications: NotificationItem[]; unreadCount: number }>('/api/notifications');
      setNotifs(res.notifications);
      setUnreadCount(res.unreadCount);
    } catch {
      // ignore
    }
  };

  useEffect(() => {
    if (user) loadNotifs();
  }, [user]);

  if (!user) return null;

  const navItems: NavItem[] = [
    { to: getDashboardPath(user.role), label: 'Dashboard', icon: LayoutDashboard, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/events', label: 'Browse Events', icon: Compass, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/calendar', label: 'Scheduling Calendar', icon: CalendarDays, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/events/create', label: 'Create Event', icon: PlusCircle, roles: ['ADMIN', 'ORGANIZER'] },
    { to: '/registrations', label: 'My Registrations', icon: ClipboardList, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/tickets', label: 'My Tickets', icon: Ticket, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/recommendations', label: 'Recommendations', icon: Sparkles, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/venues', label: 'Venue Management', icon: Building2, roles: ['ADMIN', 'ORGANIZER'] },
    { to: '/checkin', label: 'Check-in Desk', icon: QrCode, roles: ['ADMIN', 'ORGANIZER', 'STAFF'] },
    { to: '/analytics', label: 'Analytics', icon: BarChart3, roles: ['ADMIN', 'ORGANIZER', 'STAFF'] },
    { to: '/notifications', label: 'Notifications', icon: Bell, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
    { to: '/admin/users', label: 'User Management', icon: Users, roles: ['ADMIN'] },
    { to: '/admin/audit-logs', label: 'Audit Logs', icon: ShieldCheck, roles: ['ADMIN'] },
    { to: '/profile', label: 'Profile & Settings', icon: Settings, roles: ['ADMIN', 'ORGANIZER', 'ATTENDEE', 'STAFF'] },
  ];

  const visibleNav = navItems.filter((item) => item.roles.includes(user.role));

  const handleLogout = async () => {
    await logout();
    navigate('/login');
  };

  const handleAiSend = async (e: React.FormEvent) => {
    e.preventDefault();
    const msg = aiInput.trim();
    if (!msg || aiLoading) return;
    setAiMessages((prev) => [...prev, { from: 'user', text: msg }]);
    setAiInput('');
    setAiLoading(true);
    try {
      const res = await apiFetch<{ reply: string }>('/api/ai/chat', {
        method: 'POST',
        body: JSON.stringify({ message: msg }),
      });
      setAiMessages((prev) => [...prev, { from: 'bot', text: res.reply }]);
    } catch {
      setAiMessages((prev) => [...prev, { from: 'bot', text: 'Unable to reach AI assistant right now.' }]);
    } finally {
      setAiLoading(false);
    }
  };

  const SidebarContent = () => (
    <div className="flex flex-col h-full">
      <div className="h-16 px-5 flex items-center gap-2.5 border-b border-slate-200 dark:border-slate-800">
        <div className="w-8 h-8 rounded-lg bg-indigo-600 flex items-center justify-center text-white font-bold text-sm shadow-sm">
          EF
        </div>
        <div>
          <span className="font-bold text-slate-900 dark:text-white tracking-tight">EventFlow</span>
          <span className="block text-[10px] font-medium uppercase tracking-wider text-slate-400">Enterprise SaaS</span>
        </div>
      </div>

      <nav className="flex-1 overflow-y-auto px-3 py-4 space-y-1">
        {visibleNav.map((item) => {
          const Icon = item.icon;
          return (
            <NavLink
              key={item.to}
              to={item.to}
              end={item.to === getDashboardPath(user.role) || item.to === '/events'}
              onClick={() => setMobileOpen(false)}
              className={({ isActive }) =>
                `flex items-center gap-3 px-3 py-2 rounded-lg text-sm font-medium transition-colors ${
                  isActive
                    ? 'bg-indigo-50 text-indigo-700 dark:bg-indigo-950/70 dark:text-indigo-300'
                    : 'text-slate-600 dark:text-slate-400 hover:bg-slate-100 dark:hover:bg-slate-800/70 hover:text-slate-900 dark:hover:text-white'
                }`
              }
            >
              <Icon className="w-4 h-4 shrink-0" />
              <span className="truncate">{item.label}</span>
              {item.to === '/notifications' && unreadCount > 0 && (
                <span className="ml-auto px-1.5 py-0.5 text-[10px] font-semibold rounded-full bg-indigo-600 text-white">
                  {unreadCount}
                </span>
              )}
            </NavLink>
          );
        })}
      </nav>

      <div className="p-3 border-t border-slate-200 dark:border-slate-800">
        <div className="flex items-center gap-3 px-2 py-2">
          <div className="w-8 h-8 rounded-full bg-slate-200 dark:bg-slate-700 flex items-center justify-center text-xs font-semibold text-slate-700 dark:text-slate-200">
            {user.name.slice(0, 2).toUpperCase()}
          </div>
          <div className="min-w-0 flex-1">
            <p className="text-xs font-semibold text-slate-900 dark:text-white truncate">{user.name}</p>
            <p className="text-[11px] text-slate-500 dark:text-slate-400 truncate">{user.role}</p>
          </div>
          <button
            onClick={handleLogout}
            title="Sign out"
            className="p-1.5 rounded-lg text-slate-400 hover:text-rose-600 hover:bg-rose-50 dark:hover:bg-rose-950/40"
          >
            <LogOut className="w-4 h-4" />
          </button>
        </div>
      </div>
    </div>
  );

  return (
    <div className="min-h-screen flex bg-slate-50 dark:bg-slate-950">
      {/* Desktop Sidebar */}
      <aside className="hidden lg:flex lg:w-64 lg:flex-col lg:fixed lg:inset-y-0 bg-white dark:bg-slate-900 border-r border-slate-200 dark:border-slate-800 z-30">
        <SidebarContent />
      </aside>

      {/* Mobile Sidebar */}
      {mobileOpen && (
        <div className="fixed inset-0 z-50 lg:hidden flex">
          <div className="fixed inset-0 bg-slate-950/50" onClick={() => setMobileOpen(false)} />
          <aside className="relative w-64 max-w-xs bg-white dark:bg-slate-900 h-full shadow-xl z-10">
            <button
              onClick={() => setMobileOpen(false)}
              className="absolute top-4 right-3 p-1.5 rounded-lg text-slate-500 hover:bg-slate-100 dark:hover:bg-slate-800"
            >
              <X className="w-5 h-5" />
            </button>
            <SidebarContent />
          </aside>
        </div>
      )}

      {/* Main Content */}
      <div className="flex-1 lg:pl-64 flex flex-col min-w-0">
        <header className="sticky top-0 z-20 h-16 bg-white/90 dark:bg-slate-900/90 backdrop-blur border-b border-slate-200 dark:border-slate-800 px-4 sm:px-6 flex items-center justify-between gap-4">
          <div className="flex items-center gap-3">
            <button
              onClick={() => setMobileOpen(true)}
              className="lg:hidden p-2 rounded-lg text-slate-600 dark:text-slate-300 hover:bg-slate-100 dark:hover:bg-slate-800"
            >
              <Menu className="w-5 h-5" />
            </button>
            <StatusBadge status={user.role} />
            <span className="hidden sm:inline text-xs text-slate-500 dark:text-slate-400">
              {user.organization || 'EventFlow Workspace'}
            </span>
          </div>

          <div className="flex items-center gap-2">
            <button
              onClick={toggleTheme}
              title={dark ? 'Switch to light mode' : 'Switch to dark mode'}
              className="p-2 rounded-lg text-slate-500 hover:text-slate-900 dark:text-slate-400 dark:hover:text-white hover:bg-slate-100 dark:hover:bg-slate-800"
            >
              {dark ? <Sun className="w-4 h-4" /> : <Moon className="w-4 h-4" />}
            </button>

            <div className="relative">
              <button
                onClick={() => { setNotifOpen(!notifOpen); if (!notifOpen) loadNotifs(); }}
                className="relative p-2 rounded-lg text-slate-500 hover:text-slate-900 dark:text-slate-400 dark:hover:text-white hover:bg-slate-100 dark:hover:bg-slate-800"
              >
                <Bell className="w-4 h-4" />
                {unreadCount > 0 && (
                  <span className="absolute top-1.5 right-1.5 w-2 h-2 rounded-full bg-indigo-600" />
                )}
              </button>

              {notifOpen && (
                <div className="absolute right-0 mt-2 w-80 bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl shadow-xl overflow-hidden z-40">
                  <div className="px-4 py-2.5 border-b border-slate-100 dark:border-slate-800 flex items-center justify-between">
                    <span className="text-xs font-semibold text-slate-900 dark:text-white">Notifications</span>
                    <Link
                      to="/notifications"
                      onClick={() => setNotifOpen(false)}
                      className="text-xs text-indigo-600 dark:text-indigo-400 hover:underline"
                    >
                      View all
                    </Link>
                  </div>
                  <div className="max-h-72 overflow-y-auto divide-y divide-slate-100 dark:divide-slate-800">
                    {notifs.length === 0 ? (
                      <p className="p-4 text-xs text-slate-500 text-center">No notifications yet.</p>
                    ) : (
                      notifs.slice(0, 5).map((n) => (
                        <Link
                          key={n.id}
                          to={n.link || '/notifications'}
                          onClick={() => setNotifOpen(false)}
                          className={`block px-4 py-3 hover:bg-slate-50 dark:hover:bg-slate-800/60 ${!n.isRead ? 'bg-indigo-50/40 dark:bg-indigo-950/20' : ''}`}
                        >
                          <p className="text-xs font-semibold text-slate-900 dark:text-white">{n.title}</p>
                          <p className="text-xs text-slate-500 dark:text-slate-400 line-clamp-2 mt-0.5">{n.message}</p>
                        </Link>
                      ))
                    )}
                  </div>
                </div>
              )}
            </div>

            <Link
              to="/profile"
              className="hidden sm:flex items-center gap-2 pl-2 pr-3 py-1.5 rounded-lg border border-slate-200 dark:border-slate-800 hover:bg-slate-50 dark:hover:bg-slate-800 text-xs font-medium text-slate-700 dark:text-slate-200"
            >
              <span>{user.name}</span>
            </Link>
          </div>
        </header>

        <main className="flex-1 p-4 sm:p-6 lg:p-8 max-w-7xl w-full mx-auto">
          <Outlet />
        </main>
      </div>

      {/* Floating EventFlow AI Assistant */}
      <div className="fixed bottom-5 right-5 z-40">
        {aiOpen ? (
          <div className="w-80 sm:w-96 bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-2xl shadow-2xl flex flex-col overflow-hidden">
            <div className="px-4 py-3 bg-indigo-600 text-white flex items-center justify-between">
              <div className="flex items-center gap-2">
                <Bot className="w-4 h-4" />
                <span className="text-sm font-semibold">EventFlow AI Assistant</span>
              </div>
              <button onClick={() => setAiOpen(false)} className="hover:opacity-80">
                <X className="w-4 h-4" />
              </button>
            </div>
            <div className="h-72 overflow-y-auto p-3 space-y-2.5 text-xs">
              {aiMessages.map((m, i) => (
                <div
                  key={i}
                  className={`p-2.5 rounded-xl max-w-[85%] leading-relaxed ${
                    m.from === 'user'
                      ? 'ml-auto bg-indigo-600 text-white'
                      : 'bg-slate-100 dark:bg-slate-800 text-slate-800 dark:text-slate-200'
                  }`}
                >
                  {m.text}
                </div>
              ))}
              {aiLoading && <p className="text-slate-400 italic">Thinking...</p>}
            </div>
            <form onSubmit={handleAiSend} className="p-2.5 border-t border-slate-200 dark:border-slate-800 flex gap-2">
              <input
                value={aiInput}
                onChange={(e) => setAiInput(e.target.value)}
                placeholder="Ask about events, promos..."
                className="flex-1 px-3 py-1.5 text-xs rounded-lg border border-slate-200 dark:border-slate-700 bg-slate-50 dark:bg-slate-800 focus:outline-none focus:ring-2 focus:ring-indigo-500"
              />
              <button
                type="submit"
                disabled={aiLoading}
                className="p-2 rounded-lg bg-indigo-600 text-white hover:bg-indigo-700 disabled:opacity-50"
              >
                <Send className="w-3.5 h-3.5" />
              </button>
            </form>
          </div>
        ) : (
          <button
            onClick={() => setAiOpen(true)}
            className="flex items-center gap-2 px-4 py-2.5 rounded-full bg-indigo-600 hover:bg-indigo-700 text-white text-sm font-medium shadow-lg"
          >
            <Bot className="w-4 h-4" />
            <span className="hidden sm:inline">Ask AI</span>
          </button>
        )}
      </div>
    </div>
  );
};
