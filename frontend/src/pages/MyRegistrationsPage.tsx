import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { apiFetch } from '../services/api';
import { Registration, WaitlistEntry } from '../types';
import { StatusBadge } from '../components/StatusBadge';
import { ConfirmDialog } from '../components/ConfirmDialog';
import { useToast } from '../context/ToastContext';
import { formatDateTime } from '../components/EventCard';

export const MyRegistrationsPage: React.FC = () => {
  const { showToast } = useToast();
  const [regs, setRegs] = useState<Registration[]>([]);
  const [waitlist, setWaitlist] = useState<WaitlistEntry[]>([]);
  const [loading, setLoading] = useState(true);
  const [cancelTarget, setCancelTarget] = useState<Registration | null>(null);
  const [cancelling, setCancelling] = useState(false);

  const load = async () => {
    setLoading(true);
    try {
      const res = await apiFetch<{ registrations: Registration[]; waitlist: WaitlistEntry[] }>('/api/registrations/mine');
      setRegs(res.registrations);
      setWaitlist(res.waitlist);
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    load();
  }, []);

  const confirmCancel = async () => {
    if (!cancelTarget) return;
    setCancelling(true);
    try {
      const res = await apiFetch<{ waitlistPromoted: boolean }>(`/api/registrations/${cancelTarget.id}/cancel`, {
        method: 'POST',
      });
      showToast(
        res.waitlistPromoted
          ? 'Registration cancelled. Next attendee on the waitlist was automatically promoted!'
          : 'Registration cancelled.',
        'info'
      );
      setCancelTarget(null);
      await load();
    } catch (err) {
      showToast(err instanceof Error ? err.message : 'Cancellation failed', 'error');
    } finally {
      setCancelling(false);
    }
  };

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading registrations...</div>;

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">My Registrations</h1>
        <p className="text-sm text-slate-500 dark:text-slate-400">Manage your event bookings, cancellations, and waitlist positions.</p>
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
        <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Registrations ({regs.length})</h2>
        {regs.length === 0 ? (
          <div className="py-8 text-center text-sm text-slate-500">
            No registrations yet. <Link to="/events" className="text-indigo-600 hover:underline">Browse events</Link>
          </div>
        ) : (
          <div className="overflow-x-auto">
            <table className="w-full text-left text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-slate-800 text-slate-500">
                  <th className="py-2.5 pr-4 font-medium">Event</th>
                  <th className="py-2.5 pr-4 font-medium">Tier</th>
                  <th className="py-2.5 pr-4 font-medium">Date</th>
                  <th className="py-2.5 pr-4 font-medium">Paid</th>
                  <th className="py-2.5 pr-4 font-medium">Status</th>
                  <th className="py-2.5 font-medium text-right">Actions</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-100 dark:divide-slate-800">
                {regs.map((r) => (
                  <tr key={r.id}>
                    <td className="py-3 pr-4">
                      <Link to={`/events/${r.eventId}`} className="font-medium text-slate-900 dark:text-white hover:text-indigo-600">
                        {r.eventTitle}
                      </Link>
                      <p className="text-[11px] text-slate-500">{r.venueName}</p>
                    </td>
                    <td className="py-3 pr-4 text-slate-600 dark:text-slate-300">{r.tierName}</td>
                    <td className="py-3 pr-4 text-slate-500">{formatDateTime(r.startTime)}</td>
                    <td className="py-3 pr-4 font-medium">${r.totalPaid.toFixed(2)}</td>
                    <td className="py-3 pr-4"><StatusBadge status={r.status} /></td>
                    <td className="py-3 text-right space-x-3">
                      {r.status === 'CONFIRMED' && (
                        <>
                          <Link to="/tickets" className="text-indigo-600 dark:text-indigo-400 hover:underline">QR Ticket</Link>
                          {!r.checkedIn && (
                            <button onClick={() => setCancelTarget(r)} className="text-rose-600 hover:underline">
                              Cancel
                            </button>
                          )}
                        </>
                      )}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        )}
      </div>

      {waitlist.length > 0 && (
        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Waitlist Entries</h2>
          <div className="space-y-2.5">
            {waitlist.map((w) => (
              <div key={w.id} className="p-3.5 rounded-xl border border-slate-100 dark:border-slate-800 flex items-center justify-between text-xs">
                <div>
                  <p className="font-semibold text-slate-900 dark:text-white">{w.eventTitle}</p>
                  <p className="text-slate-500 mt-0.5">{w.tierName} · Position #{w.position}</p>
                </div>
                <StatusBadge status={w.status} />
              </div>
            ))}
          </div>
        </div>
      )}

      <ConfirmDialog
        open={Boolean(cancelTarget)}
        title="Cancel Registration"
        message={`Cancel your ticket for "${cancelTarget?.eventTitle}"? If someone is on the waitlist, they will be automatically promoted.`}
        confirmLabel="Cancel Registration"
        danger
        loading={cancelling}
        onConfirm={confirmCancel}
        onCancel={() => setCancelTarget(null)}
      />
    </div>
  );
};
