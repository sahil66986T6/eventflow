import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { Calendar, DollarSign, Ticket, UserCheck, ShieldCheck, Users } from 'lucide-react';
import { Bar, Doughnut } from 'react-chartjs-2';
import { Chart as ChartJS, CategoryScale, LinearScale, BarElement, ArcElement, Tooltip, Legend } from 'chart.js';
import { apiFetch } from '../services/api';
import { AnalyticsData, AuditLog } from '../types';
import { StatCard } from '../components/StatCard';

ChartJS.register(CategoryScale, LinearScale, BarElement, ArcElement, Tooltip, Legend);

export const AdminDashboard: React.FC = () => {
  const [analytics, setAnalytics] = useState<AnalyticsData | null>(null);
  const [logs, setLogs] = useState<AuditLog[]>([]);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    Promise.all([
      apiFetch<AnalyticsData>('/api/analytics'),
      apiFetch<{ logs: AuditLog[] }>('/api/admin/audit-logs'),
    ])
      .then(([a, l]) => {
        setAnalytics(a);
        setLogs(l.logs.slice(0, 6));
      })
      .finally(() => setLoading(false));
  }, []);

  if (loading || !analytics) {
    return <div className="py-12 text-center text-sm text-slate-500">Loading system overview...</div>;
  }

  const s = analytics.summary;

  return (
    <div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-4">
        <div>
          <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Admin Dashboard</h1>
          <p className="text-sm text-slate-500 dark:text-slate-400">Platform-wide operations, revenue, and audit governance.</p>
        </div>
        <div className="flex gap-2">
          <Link to="/admin/users" className="px-3.5 py-2 rounded-lg border border-slate-200 dark:border-slate-700 text-xs font-medium hover:bg-slate-100 dark:hover:bg-slate-800 flex items-center gap-1.5">
            <Users className="w-3.5 h-3.5" /> Manage Users
          </Link>
          <Link to="/admin/audit-logs" className="px-3.5 py-2 rounded-lg bg-indigo-600 text-white text-xs font-medium hover:bg-indigo-700 flex items-center gap-1.5">
            <ShieldCheck className="w-3.5 h-3.5" /> Audit Logs
          </Link>
        </div>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4">
        <StatCard label="Total Revenue" value={`$${s.totalRevenue.toLocaleString()}`} subtext="Confirmed ticket sales" icon={DollarSign} tone="emerald" />
        <StatCard label="Total Events" value={s.totalEvents} subtext={`${s.ongoingEvents} ongoing · ${s.publishedEvents} upcoming`} icon={Calendar} tone="indigo" />
        <StatCard label="Registrations" value={s.totalRegistrations} subtext={`${s.totalWaitlist} on waitlist`} icon={Ticket} tone="amber" />
        <StatCard label="Check-in Rate" value={`${s.checkinRate}%`} subtext={`${s.totalCheckins} attendees checked in`} icon={UserCheck} tone="indigo" />
      </div>

      <div className="grid grid-cols-1 lg:grid-cols-3 gap-6">
        <div className="lg:col-span-2 bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Revenue by Event Category</h2>
          <div className="h-64">
            <Bar
              data={{
                labels: analytics.byCategory.map((c) => c.category),
                datasets: [{
                  label: 'Revenue ($)',
                  data: analytics.byCategory.map((c) => c.revenue),
                  backgroundColor: '#4f46e5',
                  borderRadius: 6,
                }],
              }}
              options={{ responsive: true, maintainAspectRatio: false, plugins: { legend: { display: false } } }}
            />
          </div>
        </div>

        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Registrations Share</h2>
          <div className="h-64 flex items-center justify-center">
            <Doughnut
              data={{
                labels: analytics.byCategory.map((c) => c.category),
                datasets: [{
                  data: analytics.byCategory.map((c) => c.registrations),
                  backgroundColor: ['#4f46e5', '#0ea5e9', '#10b981', '#f59e0b', '#ec4899', '#8b5cf6', '#64748b'],
                  borderWidth: 0,
                }],
              }}
              options={{ responsive: true, maintainAspectRatio: false }}
            />
          </div>
        </div>
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
        <div className="flex items-center justify-between mb-4">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white">Recent Audit Activity</h2>
          <Link to="/admin/audit-logs" className="text-xs text-indigo-600 dark:text-indigo-400 hover:underline">View all logs →</Link>
        </div>
        <div className="overflow-x-auto">
          <table className="w-full text-left text-xs">
            <thead>
              <tr className="border-b border-slate-200 dark:border-slate-800 text-slate-500">
                <th className="py-2 pr-4 font-medium">Action</th>
                <th className="py-2 pr-4 font-medium">Actor</th>
                <th className="py-2 pr-4 font-medium">Entity</th>
                <th className="py-2 font-medium">Timestamp</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-100 dark:divide-slate-800">
              {logs.map((l) => (
                <tr key={l.id}>
                  <td className="py-2.5 pr-4 font-mono font-medium text-slate-900 dark:text-white">{l.action}</td>
                  <td className="py-2.5 pr-4 text-slate-600 dark:text-slate-300">{l.userEmail || 'system'}</td>
                  <td className="py-2.5 pr-4 text-slate-500">{l.entityType} #{l.entityId}</td>
                  <td className="py-2.5 text-slate-500">{l.createdAt}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
};
